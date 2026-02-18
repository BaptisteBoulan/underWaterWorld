#version 430 core

layout(local_size_x = 256) in;

layout (std430, binding = 1) readonly buffer TriangleBuffer { ivec4 triangles[]; };
layout (std430, binding = 2) readonly buffer PositionBuffer { vec4 positions[]; };

struct Cell {
    uint offset;
    uint count;
};
layout (std430, binding = 5) readonly buffer GridCells { Cell cells[]; };
layout (std430, binding = 6) writeonly buffer GridTriangleIndices { int gridTriangleIndices[]; };
layout (std430, binding = 8) buffer GlobalCounter { uint cellCounters[]; };

struct GridParams {
    vec3 min;
    vec3 max;
    ivec3 resolution;
};

uniform int numTriangles;
uniform GridParams gridParams;

void main() {
    uint tid = gl_GlobalInvocationID.x;
    if (tid >= numTriangles) return;

    ivec3 idx = triangles[tid].xyz;
    vec3 a = positions[idx.x].xyz;
    vec3 b = positions[idx.y].xyz;
    vec3 c = positions[idx.z].xyz;

    vec3 triMin = min(a, min(b, c));
    vec3 triMax = max(a, max(b, c));

    vec3 cellSize = (gridParams.max - gridParams.min) / vec3(gridParams.resolution);
    ivec3 cellMin = ivec3((triMin - gridParams.min) / cellSize);
    ivec3 cellMax = ivec3((triMax - gridParams.min) / cellSize);

    cellMin = clamp(cellMin, ivec3(0), gridParams.resolution - 1);
    cellMax = clamp(cellMax, ivec3(0), gridParams.resolution - 1);

    for (int z = cellMin.z; z <= cellMax.z; z++) {
        for (int y = cellMin.y; y <= cellMax.y; y++) {
            for (int x = cellMin.x; x <= cellMax.x; x++) {
                int cellIdx = x + gridParams.resolution.x * (y + gridParams.resolution.y * z);
                
                // Get local offset and increment counter
                uint localOffset = atomicAdd(cellCounters[cellIdx], 1);
                
                // Store triangle index
                gridTriangleIndices[cells[cellIdx].offset + localOffset] = int(tid);
            }
        }
    }
}
