#version 430 core

layout (local_size_x = 256) in;

struct Boid {
    vec4 position, velocity, right, up;
};

layout (std430, binding = 2) coherent buffer PositionBuffer { vec4 positions[]; };
layout (std430, binding = 7) coherent buffer BoidsBuffer    { Boid boids[]; };


uniform int numStaticVertices;
uniform int numBoids;

void main() {
    int idx = int(gl_GlobalInvocationID.x);

    if (idx >= numBoids) return;

    int posIdx = numStaticVertices + 5 * idx;
    Boid boid = boids[idx];

    vec3 forward = normalize(boid.velocity.xyz);

    positions[posIdx]     = boid.position + 0.5f * vec4(forward, 0.0);
    positions[posIdx + 1] = boid.position + 0.15f * boid.up;
    positions[posIdx + 2] = boid.position + 0.15f * boid.right;
    positions[posIdx + 3] = boid.position - 0.15f * boid.up;
    positions[posIdx + 4] = boid.position - 0.15f * boid.right;
}
