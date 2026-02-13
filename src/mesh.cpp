#include "Mesh.h"

Mesh::Mesh(MeshType meshType, glm::vec3 albedo, glm::vec3 specular) {
    position = glm::vec3(-5,0,1);
    eulers = glm::vec3(0);
    scale = glm::vec3(3);

    if (meshType == MeshType::CUBE) {
        positions = {
            glm::vec3(-0.5f, -0.5f,  0.5f),
            glm::vec3( 0.5f, -0.5f,  0.5f),
            glm::vec3( 0.5f,  0.5f,  0.5f),
            glm::vec3(-0.5f,  0.5f,  0.5f),

            // Back face vertices
            glm::vec3(-0.5f, -0.5f, -0.5f),
            glm::vec3( 0.5f, -0.5f, -0.5f),
            glm::vec3( 0.5f,  0.5f, -0.5f),
            glm::vec3(-0.5f,  0.5f, -0.5f),
        };

        indices = {
            {0, 1, 2}, {2, 3, 0},

            {5, 4, 7}, {7, 6, 5},

            {4, 0, 3}, {3, 7, 4},

            {1, 5, 6}, {6, 2, 1},

            {3, 2, 6}, {6, 7, 3},

            {4, 5, 1}, {1, 0, 4}
        };
    } else if (true || meshType == MeshType::PLANE) {
        
        positions = {
            glm::vec3(-0.5f,  0.0f,  0.5f),
            glm::vec3( 0.5f,  0.0f,  0.5f),
            glm::vec3( 0.5f,  0.0f, -0.5f),
            glm::vec3(-0.5f,  0.0f, -0.5f),
        };

        indices = {
            {0, 1, 2}, {2, 3, 0},
        };
    }

    this->albedo = albedo;
    this->specular = specular;
}

Mesh::Mesh(std::vector<glm::vec3> vertices, std::vector<glm::ivec3> indices) : positions(vertices), indices(indices) { 
    this->albedo = glm::vec3(1.0f, 0.5f, 0.0f);
    this->specular = glm::vec3(1.0f, 0.5f, 0.0f);
}

void Mesh::applyTransforms() {
    glm::mat4 model = glm::mat4(1.0f);

    // Translate
    model = glm::translate(model, position);

    // Rotate
    model = glm::rotate(model, eulers.z, glm::vec3(0,0,1));
    model = glm::rotate(model, eulers.y, glm::vec3(0,1,0));
    model = glm::rotate(model, eulers.x, glm::vec3(1,0,0));
    
    // Scale
    model = glm::scale(model, scale);
    
    localPositions.clear();
    for (const glm::vec3& p : positions) {
        localPositions.push_back(model * glm::vec4(p, 1.0f));
    }
}