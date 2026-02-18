#version 430 core

layout (local_size_x = 256) in;

struct Boid {
    vec4 position, velocity, right, up;
};

layout (std430, binding = 7) coherent buffer BoidsBuffer { Boid boids[]; };

uniform int numBoids;
uniform float dt;

uniform float neighborRadius = 5.0;
uniform float separationRadius = 2.0;
uniform float maxSpeed = 5.0;
uniform float maxForce = 10.0;

uniform float separationWeight = 1.5;
uniform float alignmentWeight = 1.0;
uniform float cohesionWeight = 1.0;
uniform float boundaryWeight = 5.0;

uniform vec3 boxMin = vec3(-45, -5, -45);
uniform vec3 boxMax = vec3(45, 45, 45);

vec3 steerTowards(vec3 velocity, vec3 targetVelocity) {
    vec3 v = normalize(targetVelocity) * maxSpeed;
    vec3 steer = v - velocity;
    if (length(steer) > maxForce) steer = normalize(steer) * maxForce;
    return steer;
}

void main() {
    uint idx = gl_GlobalInvocationID.x;
    if (idx >= numBoids) return;

    vec3 pos = boids[idx].position.xyz;
    vec3 vel = boids[idx].velocity.xyz;

    vec3 separation = vec3(0.0);
    vec3 alignment = vec3(0.0);
    vec3 cohesion = vec3(0.0);
    int neighbors = 0;
    int separationNeighbors = 0;

    for (int i = 0; i < numBoids; i++) {
        if (i == int(idx)) continue;

        vec3 otherPos = boids[i].position.xyz;
        vec3 otherVel = boids[i].velocity.xyz;
        float d = distance(pos, otherPos);

        if (d < neighborRadius) {
            alignment += otherVel;
            cohesion += otherPos;
            neighbors++;
        }

        if (d < separationRadius && d > 0.0) {
            separation += (pos - otherPos) / (d * d);
            separationNeighbors++;
        }
    }

    vec3 steering = vec3(0.0);

    if (neighbors > 0) {
        alignment /= float(neighbors);
        alignment = steerTowards(vel, alignment);

        cohesion /= float(neighbors);
        cohesion -= pos;
        cohesion = steerTowards(vel, cohesion);

        steering += alignment * alignmentWeight;
        steering += cohesion * cohesionWeight;
    }

    if (separationNeighbors > 0) {
        separation = steerTowards(vel, separation);
        steering += separation * separationWeight;
    }

    // Boundary avoidance
    vec3 boundarySteer = vec3(0.0);
    if (pos.x < boxMin.x) boundarySteer.x = 1.0;
    else if (pos.x > boxMax.x) boundarySteer.x = -1.0;
    if (pos.y < boxMin.y) boundarySteer.y = 1.0;
    else if (pos.y > boxMax.y) boundarySteer.y = -1.0;
    if (pos.z < boxMin.z) boundarySteer.z = 1.0;
    else if (pos.z > boxMax.z) boundarySteer.z = -1.0;

    if (length(boundarySteer) > 0.0) {
        steering += steerTowards(vel, boundarySteer) * boundaryWeight;
    }

    // Update velocity
    vel += steering * dt;
    if (length(vel) > maxSpeed) vel = normalize(vel) * maxSpeed;
    if (length(vel) < 0.1) vel = normalize(boids[idx].velocity.xyz) * 0.1; // Minimal movement

    // Update position
    pos += vel * dt;

    // Update orientation (Gram-Schmidt-ish)
    vec3 forward = normalize(vel);
    vec3 tempUp = vec3(0, 1, 0);
    if (abs(dot(forward, tempUp)) > 0.9) tempUp = vec3(1, 0, 0);
    vec3 right = normalize(cross(tempUp, forward));
    vec3 up = cross(forward, right);

    boids[idx].position = vec4(pos, 1.0);
    boids[idx].velocity = vec4(vel, 0.0);
    boids[idx].right = vec4(right, 0.0);
    boids[idx].up = vec4(up, 0.0);
}