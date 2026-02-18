#version 430 core

layout(local_size_x = 1) in;

struct Cell {
    uint offset;
    uint count;
};

layout(std430, binding = 5) buffer GridCells { Cell cells[]; };

uniform int numCells;

void main() {
    uint currentOffset = 0;
    for(int i = 0; i < numCells; i++) {
        cells[i].offset = currentOffset;
        currentOffset += cells[i].count;
    }
}
