#version 430 core

layout(local_size_x = 256) in;

struct Cell {
    uint offset;
    uint count;
};

layout(std430, binding = 5) buffer GridCells { Cell cells[]; };
layout(std430, binding = 8) buffer GlobalCounter { uint cellCounters[]; };

uniform int numCells;


void main() {
    uint tid = gl_GlobalInvocationID.x;
    if (tid < numCells) {
        cells[tid].offset = 0;
        cells[tid].count = 0;
        cellCounters[tid] = 0;
    }
}

