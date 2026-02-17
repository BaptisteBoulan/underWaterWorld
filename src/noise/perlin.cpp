#include "./perlin.h"

float perlin3D(const glm::vec3& p) {

    float a = 1.0f;
    float omega = 4.0f;
    int k = 3;

    float n = 0.0f;
    for (int i = 0; i < k; i++) {
        n += a * glm::perlin(omega * p);
        a /= 2.0f;
        omega *= 2.0f;
    }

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

                field.push_back(perlin3D(glm::vec3(x, y, z)) + 4.0f * y - 4.0f * (std::max(abs(x), abs(z))));
            }
        }
    }

    return field;
}