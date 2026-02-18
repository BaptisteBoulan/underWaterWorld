#include "render.h"
#include <iostream>
#include <algorithm>

// Static callback wrapper
static void windowSizeCallback(GLFWwindow* win, int w, int h) {
    glViewport(0, 0, w, h);
    Renderer* renderer = static_cast<Renderer*>(glfwGetWindowUserPointer(win));
}

Renderer::Renderer(int w, int h) : width(w), height(h), window(nullptr) {
    // Define screen quad
    quadPositions = { -1.0f, -1.0f, 0.0f, -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, -1.0f, 0.0f };
    quadUvs = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f };
    quadIndices = { 0, 1, 2, 0, 2, 3 };

    // Grid params
    gridParams = GridParams( {
        glm::vec4(-50, -50, -50, 0),
        glm::vec4( 50,  50,  50, 0),
        glm::vec4( 32,  32,  32, 0),
    });
    NUM_CELLS = gridParams.resolution.x * gridParams.resolution.y * gridParams.resolution.z;
}

Renderer::~Renderer() {
    glDeleteProgram(renderShader);
    glDeleteProgram(rayTracingShader);
    glDeleteProgram(updateBoidsShader);
    glDeleteProgram(boidsMeshShader);
    if (window) glfwTerminate();
}

bool Renderer::initWindow() {
    if (!glfwInit()) {
        std::cerr << "Error: failed to initialize GLFW\n";
        return false;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window = glfwCreateWindow(width, height, "Underwater World", nullptr, nullptr);
    if (!window) {
        std::cerr << "Error: failed to create window\n";
        glfwTerminate();
        return false;
    }
    glfwMakeContextCurrent(window);
    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
    
    glfwSetWindowUserPointer(window, this);
    glfwSetWindowSizeCallback(window, windowSizeCallback);
    glViewport(0, 0, width, height);
    
    // Hide Cursor
    glfwSetCursorPos(window, width / 2, height / 2);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);

    return true;
}

void Renderer::initGL() {
    initShaders();
    initTextures();
    initScreenQuad();
}

void Renderer::initShaders() {
    renderShader = createShaderProgram({ {"shaders/vertex.glsl", ShaderType::VERTEX}, {"shaders/fragment.glsl", ShaderType::FRAGMENT} });
    rayTracingShader = createShaderProgram({ {"shaders/rayTracing.glsl", ShaderType::COMPUTE} });
    updateBoidsShader = createShaderProgram({ {"shaders/updateBoids.glsl", ShaderType::COMPUTE} });
    boidsMeshShader = createShaderProgram({ {"shaders/boidsMesh.glsl", ShaderType::COMPUTE} });
    
    clearGridShader = createShaderProgram({ {"shaders/clearGrid.glsl", ShaderType::COMPUTE} });
    buildGridShader = createShaderProgram({ {"shaders/buildGrid.glsl", ShaderType::COMPUTE} });
    calculateOffsetsShader = createShaderProgram({ {"shaders/calculateOffsets.glsl", ShaderType::COMPUTE} });
    populateGridShader = createShaderProgram({ {"shaders/populateGrid.glsl", ShaderType::COMPUTE} });

    // Cache Uniform Locations
    fovLocation         = glGetUniformLocation(rayTracingShader, "FOV");
    camPosLocation      = glGetUniformLocation(rayTracingShader, "camPos");
    forwardsLocation    = glGetUniformLocation(rayTracingShader, "forwards");
    upLocation          = glGetUniformLocation(rayTracingShader, "up");
    rightLocation       = glGetUniformLocation(rayTracingShader, "right");
    timeLocation        = glGetUniformLocation(rayTracingShader, "time");
    dtLocation          = glGetUniformLocation(updateBoidsShader, "dt");
    subPosLoc           = glGetUniformLocation(updateBoidsShader, "subPos");
    
    gridMinLoc          = glGetUniformLocation(rayTracingShader, "gridParams.min");
    gridMaxLoc          = glGetUniformLocation(rayTracingShader, "gridParams.max");
    gridResLoc          = glGetUniformLocation(rayTracingShader, "gridParams.resolution");

    // Pass uniforms
    glUseProgram(rayTracingShader);
    glUniform3f(gridMinLoc, (float)gridParams.min.x, (float)gridParams.min.y, (float)gridParams.min.z);
    glUniform3f(gridMaxLoc, (float)gridParams.max.x, (float)gridParams.max.y, (float)gridParams.max.z);
    glUniform3i(gridResLoc, (int)gridParams.resolution.x, (int)gridParams.resolution.y, (int)gridParams.resolution.z);

    glUseProgram(clearGridShader);
    glUniform1i(glGetUniformLocation(clearGridShader, "numCells"), NUM_CELLS);

    glUseProgram(populateGridShader);
    glUniform3f(glGetUniformLocation(populateGridShader, "gridParams.min"), (float)gridParams.min.x, (float)gridParams.min.y, (float)gridParams.min.z);
    glUniform3f(glGetUniformLocation(populateGridShader, "gridParams.max"), (float)gridParams.max.x, (float)gridParams.max.y, (float)gridParams.max.z);
    glUniform3i(glGetUniformLocation(populateGridShader, "gridParams.resolution"), (int)gridParams.resolution.x, (int)gridParams.resolution.y, (int)gridParams.resolution.z);

    glUseProgram(updateBoidsShader);
    glUniform3f(glGetUniformLocation(updateBoidsShader, "gridParams.min"), (float)gridParams.min.x, (float)gridParams.min.y, (float)gridParams.min.z);
    glUniform3f(glGetUniformLocation(updateBoidsShader, "gridParams.max"), (float)gridParams.max.x, (float)gridParams.max.y, (float)gridParams.max.z);
    glUniform3i(glGetUniformLocation(updateBoidsShader, "gridParams.resolution"), (int)gridParams.resolution.x, (int)gridParams.resolution.y, (int)gridParams.resolution.z);
}

void Renderer::initTextures() {
    glGenTextures(1, &screenTex);
    glBindTexture(GL_TEXTURE_2D, screenTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, (void*)0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::initScreenQuad() {
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    glGenBuffers(1, &VBO_pos);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_pos);
    glBufferData(GL_ARRAY_BUFFER, quadPositions.size() * sizeof(float), quadPositions.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glGenBuffers(1, &VBO_uvs);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_uvs);
    glBufferData(GL_ARRAY_BUFFER, quadUvs.size() * sizeof(float), quadUvs.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);

    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, quadIndices.size() * sizeof(unsigned int), quadIndices.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
}

void Renderer::loadSceneData(Scene& scene) {
    NUM_VERTICES = (int)scene.globalPositions.size();
    NUM_TRIANGLES = (int)scene.globalIndices.size();

    // Assuming initBuffer is a helper available globally or static
    initBuffer(1, trianglesSSBO, scene.globalIndices);
    initBuffer(2, positionsSSBO, scene.globalPositions);
    initBuffer(3, albedosSSBO, scene.globalAlbedos);
    initBuffer(4, specularSSBO, scene.globalSpeculars);
    initBuffer(7, boidsSSBO, scene.boids);

    // Grid Buffers
    std::vector<glm::uvec2> emptyCells(NUM_CELLS, glm::uvec2(0));
    initBuffer(5, gridCellsSSBO, emptyCells);

    std::vector<int> emptyIndices(NUM_TRIANGLES * 16, 0);
    initBuffer(6, gridTriangleIndicesSSBO, emptyIndices);

    std::vector<uint32_t> emptyCounters(NUM_CELLS, 0);
    initBuffer(8, globalCounterSSBO, emptyCounters);

    // Initial Shader setup based on scene
    glUseProgram(rayTracingShader);    
    glUniform1i(glGetUniformLocation(rayTracingShader, "NUM_TRIANGLES"), scene.getTotalTriangles());

    glUseProgram(updateBoidsShader);
    glUniform1i(glGetUniformLocation(updateBoidsShader, "numBoids"), scene.getNumBoids());
    glUniform1i(glGetUniformLocation(updateBoidsShader, "numStaticTriangles"), scene.getNumStaticTriangles());

    glUseProgram(boidsMeshShader);
    glUniform1i(glGetUniformLocation(boidsMeshShader, "numBoids"), scene.getNumBoids());
    glUniform1i(glGetUniformLocation(boidsMeshShader, "numStaticVertices"), scene.getNumStaticVertices());
    
    // Set camera aspect
    scene.getCamera()->setAspectRatio((float)width / (float)height);
    scene.getCamera()->setWindowSize(width, height);
    scene.getCamera()->setFoV(glm::radians(45.0f));
}

void Renderer::buildGrid(Scene& scene) {
    int numTriangles = scene.getTotalTriangles();

    // Pass 1: Clear
    glUseProgram(clearGridShader);
    glUniform1i(glGetUniformLocation(clearGridShader, "numCells"), NUM_CELLS);
    dispatchCompute(clearGridShader, (NUM_CELLS + 255) / 256);

    // Pass 2: Count
    glUseProgram(buildGridShader);
    glUniform1i(glGetUniformLocation(buildGridShader, "numTriangles"), numTriangles);
    glUniform3f(glGetUniformLocation(buildGridShader, "gridParams.min"), (float)gridParams.min.x, (float)gridParams.min.y, (float)gridParams.min.z);
    glUniform3f(glGetUniformLocation(buildGridShader, "gridParams.max"), (float)gridParams.max.x, (float)gridParams.max.y, (float)gridParams.max.z);
    glUniform3i(glGetUniformLocation(buildGridShader, "gridParams.resolution"), (int)gridParams.resolution.x, (int)gridParams.resolution.y, (int)gridParams.resolution.z);
    dispatchCompute(buildGridShader, (numTriangles + 255) / 256);

    // Pass 3: Calculate Offsets
    glUseProgram(calculateOffsetsShader);
    glUniform1i(glGetUniformLocation(calculateOffsetsShader, "numCells"), NUM_CELLS);
    dispatchCompute(calculateOffsetsShader, 1);

    // Pass 4: Populate
    glUseProgram(populateGridShader);
    glUniform1i(glGetUniformLocation(populateGridShader, "numTriangles"), numTriangles);
    dispatchCompute(populateGridShader, (numTriangles + 255) / 256);
}

void Renderer::update(float dt, Scene& scene) {
    scene.updateSubmarine(window, dt);

    // Update submarine vertices on GPU
    std::vector<glm::vec4> subPos = scene.getSubmarine()->getTransformedPositions();
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, positionsSSBO);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, scene.getSubmarineVertexOffset() * sizeof(glm::vec4), subPos.size() * sizeof(glm::vec4), subPos.data());

    glUseProgram(updateBoidsShader);
    glUniform1f(dtLocation, std::min(0.02f, dt));
    glm::vec3 sPos = scene.getSubmarine()->position;
    glUniform3f(subPosLoc, sPos.x, sPos.y, sPos.z);
    dispatchCompute(updateBoidsShader, scene.getNumBoidsGroups());

    glUseProgram(boidsMeshShader);
    dispatchCompute(boidsMeshShader, scene.getNumBoidsGroups());

    buildGrid(scene);
}

void Renderer::render(Scene& scene) {
    Camera* cam = scene.getCamera();

    // --- COMPUTE PASS (Ray Tracing) ---
    glUseProgram(rayTracingShader);

    glm::vec3 camPos = cam->getPosition();
    glm::vec3 forwards = cam->getForwards();
    glm::vec3 up = cam->getUp();
    glm::vec3 right = cam->getRight();

    glUniform1f(fovLocation, cam->getFov());
    glUniform3f(camPosLocation, camPos.x, camPos.y, camPos.z);
    glUniform3f(forwardsLocation, forwards.x, forwards.y, forwards.z);
    glUniform3f(upLocation, up.x, up.y, up.z);
    glUniform3f(rightLocation, right.x, right.y, right.z);
    
    glUniform3f(gridMinLoc, gridParams.min.x, gridParams.min.y, gridParams.min.z);
    glUniform3f(gridMaxLoc, gridParams.max.x, gridParams.max.y, gridParams.max.z);
    glUniform3i(gridResLoc, gridParams.resolution.x, gridParams.resolution.y, gridParams.resolution.z);
    glUniform1f(timeLocation, (float)glfwGetTime());

    glBindImageTexture(0, screenTex, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);

    GLuint groups_x = (GLuint)ceil(width / 8.0f);
    GLuint groups_y = (GLuint)ceil(height / 4.0f);
    glDispatchCompute(groups_x, groups_y, 1);
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

    // --- RENDER PASS (Draw Quad) ---
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(renderShader);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, screenTex);
    glUniform1i(glGetUniformLocation(renderShader, "screen"), 0);

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, (GLsizei)quadIndices.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

bool Renderer::shouldClose() const { return glfwWindowShouldClose(window) || glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS; }
void Renderer::swapBuffers() { glfwSwapBuffers(window); }
void Renderer::pollEvents() { glfwPollEvents(); }
void Renderer::updateWindowTitle(float fps) {
    std::string title = "Renderze RTX - " + std::to_string((int)fps) + " FPS";
    glfwSetWindowTitle(window, title.c_str());
}