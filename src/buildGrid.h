#include "config.h"

struct GridParams {
    glm::vec4 min;
    glm::vec4 max;
    glm::ivec4 resolution;
};

void getDataFromGPU(GLuint ssbo, std::vector<glm::vec4> data) {};

void buildGrid() {
    GLuint positionsSSBO, gridCellsSSBO, gridTriangleIndicesSSBO;
    std::vector<glm::vec4> globalPositions;
    std::vector<glm::ivec4> globalIndices;
    GridParams gridParams;

    getDataFromGPU(positionsSSBO, globalPositions);

    glm::vec4 minBound(1e10f);
    glm::vec4 maxBound(-1e10f);
    for (const auto& pos : globalPositions) {
        minBound = glm::min(minBound, pos);
        maxBound = glm::max(maxBound, pos);
    }
    minBound -= glm::vec4(0.1f);
    maxBound += glm::vec4(0.1f);

    gridParams.min = minBound;
    gridParams.max = maxBound;
    gridParams.resolution = glm::ivec4(32, 32, 32, 32);

    int numCells = gridParams.resolution.x * gridParams.resolution.y * gridParams.resolution.z;
    std::vector<std::vector<int>> cpuGrid(numCells);

    glm::vec4 cellSize = (maxBound - minBound) / glm::vec4(gridParams.resolution);

    int totalTriangles;
    for (int i = 0; i < totalTriangles; i++) {
        glm::ivec4 idx = globalIndices[i];
        glm::vec4 a =globalPositions[idx.x];
        glm::vec4 b =globalPositions[idx.y];
        glm::vec4 c =globalPositions[idx.z];

        glm::vec4 triMin = glm::min(a, glm::min(b, c));
        glm::vec4 triMax = glm::max(a, glm::max(b, c));

        glm::ivec4 cellMin = glm::floor((triMin - minBound) / cellSize);
        glm::ivec4 cellMax = glm::floor((triMax - minBound) / cellSize);


        cellMin = glm::clamp(cellMin, glm::ivec4(0), gridParams.resolution - 1);
        cellMax = glm::clamp(cellMax, glm::ivec4(0), gridParams.resolution - 1);


        for (int z = cellMin.z; z <= cellMax.z; z++) {
            for (int y = cellMin.y; y <= cellMax.y; y++) {
                for (int x = cellMin.x; x <= cellMax.x; x++) {
                    int cellIdx = x + gridParams.resolution.x * (y + gridParams.resolution.y * z);
                    cpuGrid[cellIdx].push_back(i);
                }
            }
        }
    }

    std::vector<glm::ivec2> gridCells(numCells);
    std::vector<int> gridTriangleIndices;

    for (int i = 0; i < numCells; i++) {
        gridCells[i].x = (int)gridTriangleIndices.size();
        gridCells[i].y = (int)cpuGrid[i].size();
        for (int triIdx : cpuGrid[i]) {
            gridTriangleIndices.push_back(triIdx);
        }
    }

    // Upload to SSBOs
    initBuffer(5, gridCellsSSBO, gridCells);
    initBuffer(6, gridTriangleIndicesSSBO, gridTriangleIndices);

} 