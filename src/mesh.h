#include "config.h"

enum class MeshType {
    CUBE,
    PLANE,
    COMPLEXE_MESH,
};


class Mesh {
    private:
        std::vector<glm::vec3> positions, localPositions;
        glm::vec3 albedo, specular;
        std::vector<glm::ivec3> indices;
        glm::vec3 position, eulers, scale;

    public:
        Mesh() : Mesh(MeshType::CUBE) { };
        Mesh(MeshType meshType) : Mesh(MeshType::CUBE, glm::vec3(1), glm::vec3(0)) { };
        Mesh(MeshType meshType, glm::vec3 albedo, glm::vec3 specular);
        Mesh(std::vector<glm::vec3> vertices, std::vector<glm::ivec3> indices);
        void applyTransforms();

        void setPositions(std::vector<glm::vec3> positions) { this->positions = positions; }
        void setAlbedo(glm::vec3 albedo) { this->albedo = albedo; }
        void setSpecular(glm::vec3 specular) { this->specular = specular; }
        void setIndices(std::vector<glm::ivec3> indices) {this->indices = indices; }
        void setPosition(glm::vec3 position) { this->position = position; }
        void setEulers(glm::vec3 eulers) { this->eulers = eulers; }
        void setScale(glm::vec3 scale) { this->scale = scale; }

        std::vector<glm::vec3> getPositions() {return positions;}
        std::vector<glm::vec3> getLocalPositions() {return localPositions;}
        glm::vec3 getAlbedo() {return albedo;}
        glm::vec3 getSpecular() {return specular;}
        std::vector<glm::ivec3> getIndices() {return indices;}
        glm::vec3 getPosition() {return position;}
        glm::vec3 getEulers() {return eulers;}
        glm::vec3 getScale() {return scale;}
};