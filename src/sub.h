#pragma once
#include "config.h"

class Sub {
public:
    Sub(const std::string& objPath);
    ~Sub() = default;

    void update(GLFWwindow* window, float dt);
    
    // Getters for scene population
    const std::vector<glm::vec3>& getLocalPositions() const { return localPositions; }
    const std::vector<glm::ivec3>& getIndices() const { return indices; }
    
    // Compute world-space positions
    std::vector<glm::vec4> getTransformedPositions() const;

    glm::vec3 position = glm::vec3(0.0f, 20.0f, 0.0f);
    glm::vec3 rotation = glm::vec3(0.0f); // Pitch, Yaw, Roll
    float speed = 0.0f;
    float max_speed = 5.0f;
    float rotationSpeed = 0.5f;

private:
    void loadOBJ(const std::string& path);

    std::vector<glm::vec3> localPositions;
    std::vector<glm::ivec3> indices;
};
