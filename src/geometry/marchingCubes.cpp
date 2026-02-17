#include "marchingCubes.h"
#include "../config.h"

MarchingCubes::MarchingCubes(int size, std::vector<float> field) : size(size), field(field) {
    generateSurface();
 }

float MarchingCubes::sampleLevelSet(int x, int y, int z) {
    if (x < 0 || x >= size || y < 0 || y >= size || z < 0 || z >= size) return 100.0f; // Outside
    return field[z * size * size + y * size + x];
}

glm::vec3 MarchingCubes::getVertex(int edgeIndex, int x, int y, int z) {
    int v1 = EdgeVertexIndices[edgeIndex][0];
    int v2 = EdgeVertexIndices[edgeIndex][1];

    glm::vec3 p1(x + cubePositions[v1][0], y + cubePositions[v1][1], z + cubePositions[v1][2]);
    glm::vec3 p2(x + cubePositions[v2][0], y + cubePositions[v2][1], z + cubePositions[v2][2]);

    float val1 = sampleLevelSet((int)p1.x, (int)p1.y, (int)p1.z);
    float val2 = sampleLevelSet((int)p2.x, (int)p2.y, (int)p2.z);

    if (std::abs(val1 - val2) < 1e-5) {
        return (p1 + 0.5f * (p2 - p1)) / (float)size - glm::vec3(0.5f);
    }
    float t = (THRESHOLD - val1) / (val2 - val1);
    t = std::max(0.0f, std::min(1.0f, t));

    
    glm::vec3 interpPos = p1 + t * (p2 - p1);
    return interpPos / (float)size - glm::vec3(0.5f); // Normalize to [0,1]
}

void MarchingCubes::generateSurface() {

    vertices.clear();
    indices.clear();
    
    int indexCounter = 0;
    for (int k = 0; k < size - 1; ++k) {
        for (int j = 0; j < size - 1; ++j) {
            for (int i = 0; i < size - 1; ++i) {

                
                int cubeIndex = 0;
                if (sampleLevelSet(i + 0, j + 0, k + 0) < THRESHOLD) cubeIndex |= 1;
                if (sampleLevelSet(i + 1, j + 0, k + 0) < THRESHOLD) cubeIndex |= 2;
                if (sampleLevelSet(i + 0, j + 1, k + 0) < THRESHOLD) cubeIndex |= 4;
                if (sampleLevelSet(i + 1, j + 1, k + 0) < THRESHOLD) cubeIndex |= 8;
                if (sampleLevelSet(i + 0, j + 0, k + 1) < THRESHOLD) cubeIndex |= 16;
                if (sampleLevelSet(i + 1, j + 0, k + 1) < THRESHOLD) cubeIndex |= 32;
                if (sampleLevelSet(i + 0, j + 1, k + 1) < THRESHOLD) cubeIndex |= 64;
                if (sampleLevelSet(i + 1, j + 1, k + 1) < THRESHOLD) cubeIndex |= 128; 


                if (TriangleTable[cubeIndex][0] == -1) continue;

                for (int m = 0; TriangleTable[cubeIndex][m] != -1; m += 3) {
                    int edge1 = TriangleTable[cubeIndex][m];
                    int edge2 = TriangleTable[cubeIndex][m + 1];
                    int edge3 = TriangleTable[cubeIndex][m + 2];

                    glm::vec3 p1 = getVertex(edge1, i, j, k);
                    glm::vec3 p2 = getVertex(edge2, i, j, k);
                    glm::vec3 p3 = getVertex(edge3, i, j, k);

                    vertices.push_back(p1);

                    vertices.push_back(p2);

                    vertices.push_back(p3);
                    
                    indices.emplace_back(indexCounter++, indexCounter++, indexCounter++);
                }
            }
        }
    }
}
