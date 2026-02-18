#include "./perlin.h"
#include <map>
#include <tuple>


std::string getCacheFileName(int x, int y, int z) {
    return "field_cache_" + std::to_string(x) + "_" + std::to_string(y) + "_" + std::to_string(z) + ".bin";
}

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

    std::string filename = getCacheFileName(sizeX, sizeY, sizeZ);
    size_t totalSize = (size_t)sizeX * sizeY * sizeZ;

    // 2. Disk Cache Check (Read)
    std::ifstream inFile(filename, std::ios::binary);
    if (inFile) {
        std::vector<float> loadedField(totalSize);
        inFile.read(reinterpret_cast<char*>(loadedField.data()), totalSize * sizeof(float));
        inFile.close();

        return loadedField;
    }
    std::cout<<"No pre-computed field found, generating a new one, this might take some time..."<<std::endl;

    // 3. Generate if not found on Disk
    std::vector<float> field;
    field.reserve(totalSize);

    for (int i = 0; i < sizeX; i++) {
        float x = float(i) / sizeX - 0.5f;
        for (int j = 0; j < sizeY; j++) {
            float y = float(j) / sizeY - 0.5f;
            for (int k = 0; k < sizeZ; k++) {
                float z = float(k) / sizeZ - 0.5f;
                field.push_back(perlin3D(glm::vec3(x, y, z)) + 4.0f * y - 10.0f * (std::max(x*x, z*z)));
            }
        }
    }

    // 4. Disk Cache Save (Write)
    std::ofstream outFile(filename, std::ios::binary);
    if (outFile) {
        outFile.write(reinterpret_cast<const char*>(field.data()), field.size() * sizeof(float));
        outFile.close();
    }
    return field;
}