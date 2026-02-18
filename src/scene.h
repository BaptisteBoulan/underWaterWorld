#pragma once
#include "config.h"
#include "camera.h"
#include "geometry/marchingCubes.h"
#include "boids/boid.h"

class Scene {
public:
    Scene();
    ~Scene();

    void init();
    void updateCamera(struct GLFWwindow* window, float dt);

    // Getters for Renderer
    Camera* getCamera() { return camera; }
    
    // Geometry Data
    std::vector<glm::vec4> globalPositions; 
    std::vector<glm::ivec4> globalIndices; 
    std::vector<glm::vec4> globalAlbedos;
    std::vector<glm::vec4> globalSpeculars;
    std::vector<Boid> boids;
    
    int getTotalTriangles() const { return totalTriangles; }
    int getNumBoids() const { return (int)boids.size(); }
    int getNumBoidsGroups() const { return numBoidsGroups; }
    int getNumStaticVertices() const { return numStaticVertices; }
    int getNumStaticTriangles() const { return numStatictraingles; }

private:
    void addMeshToScene();

    Camera* camera;
    MarchingCubes* mc;

    int totalTriangles = 0;
    int numBoidsGroups = 0;
    int numStaticVertices = 0;
    int numStatictraingles = 0;

    // Constants
    const glm::vec3 initialCamPos = glm::vec3(0, 30, 0);
    const glm::vec3 initialEulers = glm::vec3(0, 0, 0);
};