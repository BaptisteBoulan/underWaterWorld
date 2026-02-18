#version 430 core

layout (local_size_x = 256) in;

struct Boid {
    vec4 position;
    vec4 velocity;
    vec4 right;
    vec4 up;
};

// --- Buffers ---
layout (std430, binding = 1) readonly buffer TriangleBuffer      { ivec4 triangles[]; };
layout (std430, binding = 2) readonly buffer PositionBuffer      { vec4 positions[]; };
layout (std430, binding = 5) readonly buffer GridCells           { ivec2 gridCells[]; };
layout (std430, binding = 6) readonly buffer GridTriangleIndices { int gridTriangleIndices[]; };
layout (std430, binding = 7) restrict buffer BoidsBuffer         { Boid boids[]; };

struct Triangle { vec3 a, b, c; };
struct GridParams { vec3 min; vec3 max; ivec3 resolution; };

uniform int numBoids;
uniform int numStaticTriangles;
uniform float dt;
uniform GridParams gridParams;

uniform float neighborRadius = 5.0;
uniform float separationRadius = 2.0;
uniform float maxSpeed = 5.0;
uniform float maxForce = 10.0;
uniform float avoidanceDistance = 10.0;
uniform float avoidanceWeight = 15.0;

uniform float separationWeight = 1.5;
uniform float alignmentWeight = 1.0;
uniform float cohesionWeight = 1.0;
uniform float boundaryWeight = 15.0;

uniform vec3 boxMin = vec3(-45, -45, -45);
uniform vec3 boxMax = vec3(45, 39, 45);
uniform vec3 subPos;

const float EPSILON = 0.0001;
const float FAR = 10000.0;

// --- Helper Functions ---

Triangle getTriangle(int i) {
    ivec3 idx = triangles[i].xyz;
    Triangle tri;
    tri.a = positions[idx.x].xyz;
    tri.b = positions[idx.y].xyz;
    tri.c = positions[idx.z].xyz;
    return tri;
}

bool intersectBox(vec3 ro, vec3 rd, vec3 boxMin, vec3 boxMax, out float tMin, out float tMax) {
    vec3 invRd = 1.0 / rd;
    vec3 t0 = (boxMin - ro) * invRd;
    vec3 t1 = (boxMax - ro) * invRd;
    vec3 tmin_v = min(t0, t1);
    vec3 tmax_v = max(t0, t1);
    tMin = max(max(tmin_v.x, tmin_v.y), tmin_v.z);
    tMax = min(min(tmax_v.x, tmax_v.y), tmax_v.z);
    return tMax > max(tMin, 0.0);
}

bool intersectTriangle(Triangle tri, vec3 ro, vec3 rd, out float t, out vec3 normal) {
    vec3 e1 = tri.b - tri.a;
    vec3 e2 = tri.c - tri.a;
    vec3 pvec = cross(rd, e2);
    float det = dot(e1, pvec);
    if (abs(det) < EPSILON) return false;

    float invDet = 1.0 / det;
    vec3 tvec = ro - tri.a;
    float u = dot(tvec, pvec) * invDet;
    if (u < 0.0 || u > 1.0) return false;

    vec3 qvec = cross(tvec, e1);
    float v = dot(rd, qvec) * invDet;
    if (v < 0.0 || (u + v) > 1.0) return false;

    t = dot(e2, qvec) * invDet;
    normal = normalize(cross(e1, e2));
    if (dot(normal, rd) > 0.0) normal = -normal;
    return t > EPSILON;
}

vec3 steerTowards(vec3 currentVel, vec3 targetVel) {
    if (length(targetVel) < EPSILON) return vec3(0.0);
    vec3 desired = normalize(targetVel) * maxSpeed;
    vec3 steer = desired - currentVel;
    float len = length(steer);
    if (len > maxForce) steer = (steer / len) * maxForce;
    return steer;
}

vec3 calculateAvoidance(vec3 ro, vec3 rd) {
    float tMinBox, tMaxBox;
    if (!intersectBox(ro, rd, gridParams.min, gridParams.max, tMinBox, tMaxBox)) return vec3(0.0);

    tMinBox = max(tMinBox, 0.0);
    tMaxBox = min(tMaxBox, avoidanceDistance); // clamp lookahead
    if (tMinBox > tMaxBox) return vec3(0.0);

    vec3 cellSize = (gridParams.max - gridParams.min) / vec3(gridParams.resolution);
    vec3 p = ro + tMinBox * rd + rd * EPSILON;
    ivec3 cell = ivec3(clamp((p - gridParams.min) / cellSize, vec3(0.0), vec3(gridParams.resolution - 1)));

    ivec3 step = ivec3(sign(rd));
    vec3 tDelta = abs(cellSize / rd);

    vec3 nextBoundary = gridParams.min + vec3(cell + max(step, 0)) * cellSize;
    vec3 tMax_v = (nextBoundary - ro) / rd;

    // Match ray tracer: clamp degenerate axes
    if (abs(rd.x) < 0.0001) { tMax_v.x = FAR; tDelta.x = FAR; }
    if (abs(rd.y) < 0.0001) { tMax_v.y = FAR; tDelta.y = FAR; }
    if (abs(rd.z) < 0.0001) { tMax_v.z = FAR; tDelta.z = FAR; }

    for (int i = 0; i < 32; i++) {
        if (any(lessThan(cell, ivec3(0))) || any(greaterThanEqual(cell, gridParams.resolution))) break;

        int cellIdx = cell.x + gridParams.resolution.x * (cell.y + gridParams.resolution.y * cell.z);
        ivec2 cellData = gridCells[cellIdx];

        float closestT = avoidanceDistance;
        vec3 hitNormal = vec3(0.0);
        bool hit = false;

        for (int j = 0; j < cellData.y; j++) {
            int triIdx = gridTriangleIndices[cellData.x + j];
            if (triIdx >= numStaticTriangles) continue; // Not interested in the boids triangles
            float t; vec3 n;
            if (intersectTriangle(getTriangle(triIdx), ro, rd, t, n)) {
                if (t < closestT) {
                    closestT = t;
                    hitNormal = n;
                    hit = true;
                }
            }
        }

        float tNext = min(min(tMax_v.x, tMax_v.y), tMax_v.z);

        // Only commit hit if it's within this cell (before next boundary)
        if (hit && closestT < tNext) {
            float forceMagnitude = (1.0 - (closestT / avoidanceDistance)) * maxForce;
            return hitNormal * forceMagnitude;
        }

        if (tNext > tMaxBox) break;

        if (tMax_v.x < tMax_v.y) {
            if (tMax_v.x < tMax_v.z) { cell.x += step.x; tMax_v.x += tDelta.x; }
            else                      { cell.z += step.z; tMax_v.z += tDelta.z; }
        } else {
            if (tMax_v.y < tMax_v.z) { cell.y += step.y; tMax_v.y += tDelta.y; }
            else                      { cell.z += step.z; tMax_v.z += tDelta.z; }
        }
    }
    return vec3(0,0,0);
}
void main() {
    uint idx = gl_GlobalInvocationID.x;
    if (idx >= numBoids) return;

    vec3 pos = boids[idx].position.xyz;
    vec3 vel = boids[idx].velocity.xyz;

    vec3 sepForce = vec3(0.0);
    vec3 aliSum = vec3(0.0);
    vec3 cohSum = vec3(0.0);
    int neighbors = 0;

    // --- Boid-Boid Interaction (O(N^2)) ---
    for (int i = 0; i < numBoids; i++) {
        if (i == int(idx)) continue;

        vec3 otherPos = boids[i].position.xyz;
        float d = distance(pos, otherPos);

        if (d > 0.0 && d < neighborRadius) {
            aliSum += boids[i].velocity.xyz;
            cohSum += otherPos;
            neighbors++;

            if (d < separationRadius) {
                sepForce += (pos - otherPos) / (d * d);
            }
        }
    }

    vec3 steering = vec3(0.0);

    if (neighbors > 0) {
        // Alignment: Steer towards average velocity of neighbors
        vec3 avgVel = aliSum / float(neighbors);
        steering += steerTowards(vel, avgVel) * alignmentWeight;

        // Cohesion: Steer towards average position (center of mass)
        vec3 centerOfMass = cohSum / float(neighbors);
        steering += steerTowards(vel, centerOfMass - pos) * cohesionWeight;
    }

    if (length(sepForce) > 0.0) {
        steering += steerTowards(vel, sepForce) * separationWeight;
    }

    // --- Submarine Avoidance ---
    float distToSub = distance(pos, subPos);
    float subAvoidanceRadius = 10.0;
    float subAvoidanceWeight = 20.0;
    if (distToSub < subAvoidanceRadius) {
        vec3 subRepel = normalize(pos - subPos);
        steering += steerTowards(vel, subRepel) * subAvoidanceWeight;
    }

    // --- Environment & Boundaries ---
    vec3 forward = (length(vel) > EPSILON) ? normalize(vel) : vec3(0, 0, 1);
    steering += calculateAvoidance(pos, forward) * avoidanceWeight;

    vec3 boundaryTarget = vec3(0.0);
    bool outOfBounds = false;
    if (pos.x < boxMin.x) { boundaryTarget.x = 1.0; outOfBounds = true; }
    else if (pos.x > boxMax.x) { boundaryTarget.x = -1.0; outOfBounds = true; }
    if (pos.y < boxMin.y) { boundaryTarget.y = 1.0; outOfBounds = true; }
    else if (pos.y > boxMax.y) { boundaryTarget.y = -1.0; outOfBounds = true; }
    if (pos.z < boxMin.z) { boundaryTarget.z = 1.0; outOfBounds = true; }
    else if (pos.z > boxMax.z) { boundaryTarget.z = -1.0; outOfBounds = true; }

    if (outOfBounds) {
        steering += steerTowards(vel, boundaryTarget) * boundaryWeight;
    }

    // --- Integration ---
    vel += steering * dt;
    float speed = length(vel);
    vel = (vel / speed) * maxSpeed;
    if (speed < 0.5) vel = forward * 0.5; // Maintain minimum cruise speed

    pos += vel * dt;

    // --- Update Orientation ---
    vec3 newForward = normalize(vel);
    vec3 approxUp = vec3(0, 1, 0);
    if (abs(dot(newForward, approxUp)) > 0.99) approxUp = vec3(1, 0, 0);
    vec3 right = normalize(cross(approxUp, newForward));
    vec3 up = cross(newForward, right);

    // --- Write Back ---
    boids[idx].position = vec4(pos, 1.0);
    boids[idx].velocity = vec4(vel, speed);
    boids[idx].right = vec4(right, 0.0);
    boids[idx].up = vec4(up, 0.0);
}