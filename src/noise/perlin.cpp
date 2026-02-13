#include "./perlin.h"

float perlin3D(const glm::vec3& p) {
    glm::vec3 scaledP = 4.0f * p;

    float n = glm::perlin(scaledP) + scaledP.y;

    return n;
}

std::vector<float> generateField(int sizeX, int sizeY, int sizeZ) {
    std::vector<float> field;

    for (int i = 0; i < sizeX; i++) {
        float x = float(i) / sizeX - 0.5f;
        for (int j = 0; j < sizeY; j++) {
            float y = float(j) / sizeY - 0.5f;
            for (int k = 0; k < sizeZ; k++) {
                float z = float(k) / sizeZ - 0.5f;

                field.push_back(perlin3D(glm::vec3(x, y, z)));
            }
        }
    }

    return field;
}