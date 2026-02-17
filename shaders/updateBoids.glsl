#version 430 core

layout (local_size_x = 256) in;

struct Boid {
    vec4 position, forward, right, up;
};

layout (std430, binding = 7) coherent buffer BoidsBuffer {Boid[] boids; };

uniform int numBoids;
uniform float dt;

void main() {
    int idx = int(gl_GlobalInvocationID.x);

    if (idx > numBoids) return;

    boids[idx].position += dt * boids[idx].forward;
}