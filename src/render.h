#pragma once
#include "config.h"
#include "shader.h" 
#include "scene.h"

struct GridParams {
    glm::vec4 min;
    glm::vec4 max;
    glm::ivec4 resolution;
};

class Renderer {
public:
    Renderer(int width, int height);
    ~Renderer();

    bool initWindow();
    void initGL();
    void loadSceneData(Scene& scene);
    
    void update(float dt, Scene& scene);
    void render(Scene& scene);
    
    bool shouldClose() const;
    void swapBuffers();
    void pollEvents();
    
    // For callbacks
    GLFWwindow* getWindow() { return window; }
    void updateWindowTitle(float fps);

private:
    void initShaders();
    void initScreenQuad();
    void initTextures();
    void buildGrid(Scene& scene); // Now a member function
    
    int width, height;
    GLFWwindow* window;

    // Shaders
    GLuint renderShader;
    GLuint rayTracingShader;
    GLuint updateBoidsShader, boidsMeshShader;
    GLuint clearGridShader, buildGridShader, calculateOffsetsShader, populateGridShader;

    // Textures & VAO
    GLuint screenTex;
    GLuint VAO, VBO_pos, VBO_uvs, EBO;

    // SSBOs
    GLuint trianglesSSBO, positionsSSBO, albedosSSBO, specularSSBO;
    GLuint gridCellsSSBO, gridTriangleIndicesSSBO, globalCounterSSBO;
    GLuint boidsSSBO;

    // Uniform Locations
    GLuint fovLocation, camPosLocation, forwardsLocation, upLocation, rightLocation;
    GLuint trianglesLocation, dtLocation, subPosLoc;
    GLuint gridMinLoc, gridMaxLoc, gridResLoc, numCellsLocation;
    GLuint timeLocation;

    GridParams gridParams;
    
    // Screen Quad Data
    std::vector<float> quadPositions;
    std::vector<float> quadUvs;
    std::vector<unsigned int> quadIndices;

    // Buffer sizes
    int NUM_VERTICES;
    int NUM_TRIANGLES;
    int NUM_CELLS;
};