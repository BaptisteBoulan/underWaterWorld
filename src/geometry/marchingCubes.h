#pragma once
#include "table.h"
#include "../config.h"

class MarchingCubes {
public:
    MarchingCubes(int size, std::vector<float> field);
    void generateSurface();

    std::vector<glm::vec3> getPositions() { return vertices; }
    std::vector<glm::ivec3> getIndices() { return indices; }

private:
    int size;
    std::vector<float> field;
    
    std::vector<glm::vec3> vertices;
    std::vector<glm::ivec3> indices;

    glm::vec3 getVertex(int edgeIndex, int x, int y, int z);
    float sampleLevelSet(int x, int y, int z);
    float interpolateLevelSet(glm::vec3 pos);
};
