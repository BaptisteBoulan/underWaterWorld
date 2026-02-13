#include "marchingCubes.h"
#include "../config.h"

MarchingCubes::MarchingCubes(int size, std::vector<float> field) : size(size), field(field) {
    generateSurface();
 }

float MarchingCubes::sampleLevelSet(int x, int y, int z) {
    if (x < 0 || x >= size || y < 0 || y >= size || z < 0 || z >= size) return 100.0f; // Outside
    return field[z * size * size + y * size + x];
}

float MarchingCubes::interpolateLevelSet(glm::vec3 pos) {
    // Trilinear interpolation for normals
    float px = pos.x * size - 0.5f;
    float py = pos.y * size - 0.5f;
    float pz = pos.z * size - 0.5f;
    
    int i = (int)floor(px);
    int j = (int)floor(py);
    int k = (int)floor(pz);
    
    float tx = px - i;
    float ty = py - j;
    float tz = pz - k;
    
    float result = 0.0f;
    for (int kk = 0; kk <= 1; ++kk) {
        for (int jj = 0; jj <= 1; ++jj) {
            for (int ii = 0; ii <= 1; ++ii) {
                float val = sampleLevelSet(i + ii, j + jj, k + kk);
                float weight = (ii == 0 ? (1.0f - tx) : tx) *
                               (jj == 0 ? (1.0f - ty) : ty) *
                               (kk == 0 ? (1.0f - tz) : tz);
                result += val * weight;
            }
        }
    }
    return result;
}

glm::vec3 MarchingCubes::getVertex(int edgeIndex, int x, int y, int z) {
    int v1 = EdgeVertexIndices[edgeIndex][0];
    int v2 = EdgeVertexIndices[edgeIndex][1];

    glm::vec3 p1(x + cubePositions[v1][0], y + cubePositions[v1][1], z + cubePositions[v1][2]);
    glm::vec3 p2(x + cubePositions[v2][0], y + cubePositions[v2][1], z + cubePositions[v2][2]);

    float val1 = sampleLevelSet((int)p1.x, (int)p1.y, (int)p1.z);
    float val2 = sampleLevelSet((int)p2.x, (int)p2.y, (int)p2.z);

    float t = 0.5f;
    if (std::abs(val1 - val2) > 1e-5) {
        t = val1 / (val1 - val2);
        t = std::min(1.0f, std::max(0.0f, t));
    }
    
    glm::vec3 interpPos = p1 + t * (p2 - p1);
    return interpPos / (float)size; // Normalize to [0,1]
}

void MarchingCubes::generateSurface() {

    vertices.clear();
    indices.clear();
    
    int indexCounter = 0;

    float threshold = 0.1f;

    for (int k = 0; k < size - 1; ++k) {
        for (int j = 0; j < size - 1; ++j) {
            for (int i = 0; i < size - 1; ++i) {

                
                int cubeIndex = 0;
                if (sampleLevelSet(i + 0, j + 0, k + 0) < threshold) cubeIndex |= 1;
                if (sampleLevelSet(i + 1, j + 0, k + 0) < threshold) cubeIndex |= 2;
                if (sampleLevelSet(i + 0, j + 1, k + 0) < threshold) cubeIndex |= 4;
                if (sampleLevelSet(i + 1, j + 1, k + 0) < threshold) cubeIndex |= 8;
                if (sampleLevelSet(i + 0, j + 0, k + 1) < threshold) cubeIndex |= 16;
                if (sampleLevelSet(i + 1, j + 0, k + 1) < threshold) cubeIndex |= 32;
                if (sampleLevelSet(i + 0, j + 1, k + 1) < threshold) cubeIndex |= 64;
                if (sampleLevelSet(i + 1, j + 1, k + 1) < threshold) cubeIndex |= 128; 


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
