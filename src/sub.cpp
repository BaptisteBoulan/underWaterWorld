#include "sub.h"

Sub::Sub(const std::string& objPath) {
    loadOBJ(objPath);
}

void Sub::loadOBJ(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to open OBJ file: " << path << std::endl;
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string prefix;
        ss >> prefix;

        if (prefix == "v") {
            glm::vec3 v;
            ss >> v.x >> v.y >> v.z;
            localPositions.push_back(v);
        } else if (prefix == "f") {
            glm::ivec3 f;
            std::string v1, v2, v3;
            ss >> v1 >> v2 >> v3;

            // Simple parser for "v/vt/vn" or "v//vn" or "v"
            auto parseIdx = [](const std::string& s) {
                return std::stoi(s.substr(0, s.find('/'))) - 1;
            };

            f.x = parseIdx(v1);
            f.y = parseIdx(v2);
            f.z = parseIdx(v3);
            indices.push_back(f);
        }
    }
    std::cout << "Loaded Sub from " << path << ": " << localPositions.size() << " vertices, " << indices.size() << " triangles." << std::endl;
}

void Sub::update(GLFWwindow* window, float dt) {
    // 1. Rotation Update (ZQSD and Numpad)
    rotation.z += dt;
    
    // Pitch (Up/Down)
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_8) == GLFW_PRESS) 
        rotation.x += rotationSpeed * dt;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_5) == GLFW_PRESS) 
        rotation.x -= rotationSpeed * dt;
    
    // Yaw (Left/Right)
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_4) == GLFW_PRESS) 
        rotation.y += rotationSpeed * dt;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_6) == GLFW_PRESS) 
        rotation.y -= rotationSpeed * dt;

    // Roll
    if (glfwGetKey(window, GLFW_KEY_KP_7) == GLFW_PRESS) rotation.z += rotationSpeed * dt;
    if (glfwGetKey(window, GLFW_KEY_KP_9) == GLFW_PRESS) rotation.z -= rotationSpeed * dt;

    // 2. Constant Forward Movement
    glm::mat4 rot = glm::rotate(glm::mat4(1.0f), rotation.y, glm::vec3(0, 1, 0));
    rot = glm::rotate(rot, rotation.x, glm::vec3(1, 0, 0));
    rot = glm::rotate(rot, rotation.z, glm::vec3(0, 0, 1));
    
    glm::vec3 forward = glm::vec3(rot * glm::vec4(0, 0, 1, 0));

    speed = std::max(0.0f, speed);
    if (speed < max_speed) speed = std::min(max_speed, speed + 3.0f * dt);
    position += forward * speed * dt;
}

std::vector<glm::vec4> Sub::getTransformedPositions() const {
    std::vector<glm::vec4> transformed;
    transformed.reserve(localPositions.size());

    glm::mat4 model = glm::translate(glm::mat4(1.0f), position);
    model = glm::rotate(model, rotation.y, glm::vec3(0, 1, 0));
    model = glm::rotate(model, rotation.x, glm::vec3(1, 0, 0));
    model = glm::rotate(model, rotation.z, glm::vec3(0, 0, 1));

    for (const auto& v : localPositions) {
        transformed.push_back(model * glm::vec4(v, 1.0f));
    }
    return transformed;
}
