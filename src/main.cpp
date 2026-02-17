#include "config.h"
#include "shader.h"
#include "camera.h"
#include "mesh.h"
#include "geometry/marchingCubes.h"
#include "noise/perlin.h"
#include "boids/boid.h"

GLFWwindow *window;

// Shaders
GLuint renderShader;
GLuint rayTracingShader;
GLuint updateBoidsShader, boidsMeshShader;
GLuint buildGridShader;

// Textures
GLuint screenTex;

// VAO
GLuint VAO, VBO_pos, VBO_uvs, EBO;

// SSBOS
GLuint trianglesSSBO, positionsSSBO, albedosSSBO, specularSSBO;
GLuint gridCellsSSBO, gridTriangleIndicesSSBO;
GLuint gridCounterSSBO, gridOffsetSSBO;
GLuint boidsSSBO;

struct GridParams {
    glm::vec4 min;
    glm::vec4 max;
    glm::ivec4 resolution;
} gridParams;

// Arrays
std::vector<float> positions;
std::vector<float> uvs;
std::vector<unsigned int> indices;

// Vec4 to match the gpu logic
std::vector<glm::vec4> globalPositions; 
std::vector<glm::ivec4> globalIndices; 
std::vector<glm::vec4> globalAlbedos;
std::vector<glm::vec4> globalSpeculars;
int totalTriangles = 0;

// Constantes
const int width = 800;
const int height = 600;

// Camera
Camera * camera;
float fov = glm::radians(45.0f);
glm::vec3 initialCamPos = glm::vec3(5, 50, 0);
glm::vec3 initialEulers = glm::vec3(0, 0, 0);

// Marching Cubes
MarchingCubes * mc;
Mesh * mcMesh;
int numStaticVertices = 0;

// Boids
std::vector<Boid> boids;

// Uniform locations
GLuint fovLocation;
GLuint camPosLocation;
GLuint forwardsLocation;
GLuint upLocation;
GLuint rightLocation;
GLuint trianglesLocation;
GLuint dtLocation;


GLuint gridMinLoc, gridMaxLoc, gridResLoc;

float random() { return (float)rand() / RAND_MAX; }

void windowSizeCallback(GLFWwindow* window, int width, int height) {
  camera->setAspectRatio(static_cast<float>(width)/static_cast<float>(height));
  glViewport(0, 0, (GLint)width, (GLint)height); // Dimension of the rendering region in the window
}

bool initOpenGL() {
    if (!glfwInit()) {
        std::cerr << "Error: failed to initialize GLFW\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window = glfwCreateWindow(width, height, "Renderze RTX - 0FPS", nullptr, nullptr);
    if (!window) {
        std::cerr << "Error: failed to create window\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window);
    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
    glfwSetWindowSizeCallback(window, windowSizeCallback);
    glViewport(0, 0, width, height);

    return true;
}

void initShaders() {
    renderShader = createShaderProgram({
        {"shaders/vertex.glsl", ShaderType::VERTEX},
        {"shaders/fragment.glsl", ShaderType::FRAGMENT},
    });

    rayTracingShader  = createShaderProgram({{"shaders/rayTracing.glsl",  ShaderType::COMPUTE},});
    updateBoidsShader = createShaderProgram({{"shaders/updateBoids.glsl", ShaderType::COMPUTE},});
    boidsMeshShader   = createShaderProgram({{"shaders/boidsMesh.glsl",   ShaderType::COMPUTE},});
    // buildGridShader   = createShaderProgram({{"shaders/buildGrid.glsl",   ShaderType::COMPUTE},});
}

void initCamera() {
    camera = new Camera();
    camera->setPosition(initialCamPos);
    camera->setRotation(initialEulers);
    camera-> setAspectRatio(width/height);
    camera->setFoV(fov);
    camera->setWindowSize(width, height);
    
    glfwSetCursorPos(window, width / 2, height / 2);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
}

void addMeshToScene(Mesh* mesh) {
    std::vector<glm::vec3> m_positions = mesh->getLocalPositions();
    std::vector<glm::ivec3> m_indices = mesh->getIndices();
    glm::vec3 m_albedo = mesh->getAlbedo();
    glm::vec3 m_specular = mesh->getSpecular();

    int indexOffset = (int)globalPositions.size();

    for (const auto& pos : m_positions) {
        globalPositions.push_back(glm::vec4(pos, 1.0f));
    }

    for (const auto& idx : m_indices) {
        globalIndices.push_back(glm::ivec4(
            idx.x + indexOffset, 
            idx.y + indexOffset, 
            idx.z + indexOffset, 
            0 // padding
        ));

        globalAlbedos.push_back(glm::vec4(m_albedo, 0.0f));
        globalSpeculars.push_back(glm::vec4(m_specular, 0.0f));
        
        totalTriangles++;
    }
}

void initCpuGeometry() {
    // === The Screen to output the final image ===
    positions = {
        -1.0f, -1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f, 0.0f,
         1.0f, -1.0f, 0.0f,
    };

    uvs = {
        0.0f, 0.0f,
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
    };


    indices = {
        0, 1, 2,
        0, 2, 3,
    };

    // === The Actual Scene ===

    // Marching Cubes
    int size = 32;
    std::vector<float> field = generateField(size, size, size);
    mc = new MarchingCubes(size, field);
    mcMesh = new Mesh(mc->getPositions(), mc->getIndices());
    mcMesh->setPosition(glm::vec3(0, 0, 0));
    mcMesh->setEulers(glm::vec3(0, -10, 0));
    mcMesh->setScale(glm::vec3(100));
    mcMesh->applyTransforms();

    globalPositions.clear();
    globalIndices.clear();
    globalAlbedos.clear();
    globalSpeculars.clear();
    totalTriangles = 0;

    std::vector<Mesh*> meshes = {mcMesh};
    
    for (auto mesh : meshes) {
        addMeshToScene(mesh);
    }

    numStaticVertices = (int)globalPositions.size();

    // Boids
    for (int i = -10; i < 10; i+=3) {
        for (int j = 30; j < 50; j+=3) {
            for (int k = -10; k < 10; k+=3) {
                Boid boid = Boid({
                    glm::vec4(i,j,k,0),
                    glm::vec4(0,0,1,0),
                    glm::vec4(1,0,0,0),
                    glm::vec4(0,1,0,0)
                });

                boids.push_back(boid);

                int indexOffset = (int)globalPositions.size();
                globalPositions.push_back(boid.position + 0.5f * boid.forward);
                globalPositions.push_back(boid.position + 0.3f * boid.up);
                globalPositions.push_back(boid.position - 0.3f * boid.up);

                globalIndices.push_back(glm::ivec4(
                    indexOffset, 
                    indexOffset + 1, 
                    indexOffset + 2, 
                    0 // padding
                ));

                globalAlbedos.push_back(glm::vec4(1.0f,1.0f, 1.0f, 0.0f));
                globalSpeculars.push_back(glm::vec4(1.0f,1.0f, 1.0f, 0.0f));

                totalTriangles ++;
            }
        }
    }

    std::cout << "Scene Loaded: " << totalTriangles << " triangles, " << globalPositions.size() << " vertices." << std::endl;

}


void initTextures() {
    glGenTextures(1, &screenTex);
    glBindTexture(GL_TEXTURE_2D, screenTex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, (void*)0);
    glBindTexture(GL_TEXTURE_2D, 0);
}


void buildGrid() {

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, positionsSSBO);
    glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, globalPositions.size() * sizeof(glm::vec4), globalPositions.data());

    glm::vec4 minBound(1e10f);
    glm::vec4 maxBound(-1e10f);
    for (const auto& pos : globalPositions) {
        minBound = glm::min(minBound, pos);
        maxBound = glm::max(maxBound, pos);
    }
    minBound -= glm::vec4(0.1f);
    maxBound += glm::vec4(0.1f);

    gridParams.min = minBound;
    gridParams.max = maxBound;
    gridParams.resolution = glm::ivec4(32, 32, 32, 32);

    int numCells = gridParams.resolution.x * gridParams.resolution.y * gridParams.resolution.z;
    std::vector<std::vector<int>> cpuGrid(numCells);

    glm::vec4 cellSize = (maxBound - minBound) / glm::vec4(gridParams.resolution);

    for (int i = 0; i < totalTriangles; i++) {
        glm::ivec4 idx = globalIndices[i];
        glm::vec4 a =globalPositions[idx.x];
        glm::vec4 b =globalPositions[idx.y];
        glm::vec4 c =globalPositions[idx.z];

        glm::vec4 triMin = glm::min(a, glm::min(b, c));
        glm::vec4 triMax = glm::max(a, glm::max(b, c));

        glm::ivec4 cellMin = glm::floor((triMin - minBound) / cellSize);
        glm::ivec4 cellMax = glm::floor((triMax - minBound) / cellSize);

        cellMin = glm::clamp(cellMin, glm::ivec4(0), gridParams.resolution - 1);
        cellMax = glm::clamp(cellMax, glm::ivec4(0), gridParams.resolution - 1);

        for (int z = cellMin.z; z <= cellMax.z; z++) {
            for (int y = cellMin.y; y <= cellMax.y; y++) {
                for (int x = cellMin.x; x <= cellMax.x; x++) {
                    int cellIdx = x + gridParams.resolution.x * (y + gridParams.resolution.y * z);
                    cpuGrid[cellIdx].push_back(i);
                }
            }
        }
    }

    std::vector<glm::ivec2> gridCells(numCells);
    std::vector<int> gridTriangleIndices;

    for (int i = 0; i < numCells; i++) {
        gridCells[i].x = (int)gridTriangleIndices.size();
        gridCells[i].y = (int)cpuGrid[i].size();
        for (int triIdx : cpuGrid[i]) {
            gridTriangleIndices.push_back(triIdx);
        }
    }

    // Upload to SSBOs
    glGenBuffers(1, &gridCellsSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, gridCellsSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, gridCells.size() * sizeof(glm::ivec2), gridCells.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, gridCellsSSBO);

    glGenBuffers(1, &gridTriangleIndicesSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, gridTriangleIndicesSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, gridTriangleIndices.size() * sizeof(int), gridTriangleIndices.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, gridTriangleIndicesSSBO);
    
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

    // std::cout << "Grid Built: " << gridParams.resolution.x << "x" << gridParams.resolution.y << "x" << gridParams.resolution.z << " cells, " << gridTriangleIndices.size() << " total entries." << std::endl;
}

void initGpuGeometry() {
    // --- Screen Quad Setup (VAO/VBO for rendering the result texture) ---
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    glGenBuffers(1, &VBO_pos);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_pos);
    glBufferData(GL_ARRAY_BUFFER, positions.size() * sizeof(float), positions.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glGenBuffers(1, &VBO_uvs);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_uvs);
    glBufferData(GL_ARRAY_BUFFER, uvs.size() * sizeof(float), uvs.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);

    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);

    // --- SSBO SETUP for Ray Tracing ---
    glGenBuffers(1, &trianglesSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, trianglesSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalIndices.size() * sizeof(glm::ivec4), globalIndices.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, trianglesSSBO);

    glGenBuffers(1, &positionsSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, positionsSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalPositions.size() * sizeof(glm::vec4), globalPositions.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, positionsSSBO);

    glGenBuffers(1, &albedosSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, albedosSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalAlbedos.size() * sizeof(glm::vec4), globalAlbedos.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, albedosSSBO);
    
    glGenBuffers(1, &specularSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, specularSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalSpeculars.size() * sizeof(glm::vec4), globalSpeculars.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, specularSSBO);
    
    glGenBuffers(1, &boidsSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, boidsSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, boids.size() * sizeof(Boid), boids.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, boidsSSBO);
}

void setUniforms() {
    fovLocation = glGetUniformLocation(rayTracingShader, "FOV");
    camPosLocation = glGetUniformLocation(rayTracingShader, "camPos");
    forwardsLocation = glGetUniformLocation(rayTracingShader, "forwards");
    upLocation = glGetUniformLocation(rayTracingShader, "up");
    rightLocation = glGetUniformLocation(rayTracingShader, "right");
    trianglesLocation = glGetUniformLocation(rayTracingShader, "triangles");

    gridMinLoc = glGetUniformLocation(rayTracingShader, "gridParams.min");
    gridMaxLoc = glGetUniformLocation(rayTracingShader, "gridParams.max");
    gridResLoc = glGetUniformLocation(rayTracingShader, "gridParams.resolution");
    
    dtLocation = glGetUniformLocation(updateBoidsShader, "dt");

    
    glUseProgram(updateBoidsShader);
    glUniform1i(glGetUniformLocation(updateBoidsShader, "numBoids"), (int)boids.size());

    glUseProgram(boidsMeshShader);
    glUniform1i(glGetUniformLocation(boidsMeshShader, "numBoids"), (int)boids.size());
    glUniform1i(glGetUniformLocation(boidsMeshShader, "numStaticVertices"), numStaticVertices);
}

float lastTime = 0.0f;
float timeAccumulator = 0.0f;
int frameAccumulator = 0;

void update(const float currentTimeInSec) {
    if (timeAccumulator >= 1.0f) {
        std::string titleWithFPS = "Renderze RTX - " + std::to_string(frameAccumulator) + "FPS";
        glfwSetWindowTitle(window, titleWithFPS.c_str());

        frameAccumulator = 0;
        timeAccumulator -= 1.0f;
    }
    float dt = currentTimeInSec - lastTime;
    timeAccumulator += dt;
    lastTime = currentTimeInSec;
    frameAccumulator++;

    camera->moveCamera(window, dt);
    camera->rotateCamera(window);

    glUseProgram(updateBoidsShader);
    glUniform1f(dtLocation, std::min(0.02f,dt));
    glDispatchCompute(((int)boids.size() + 255) / 256, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

    glUseProgram(boidsMeshShader);
    glDispatchCompute(((int)boids.size() + 255) / 256, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

    buildGrid();
}



void render() {
    // --- COMPUTE PASS ---
    glUseProgram(rayTracingShader);

    // Camera Uniforms
    glm::vec3 camPos = camera->getPosition();
    glm::vec3 forwards = camera->getForwards();
    glm::vec3 up = camera->getUp();
    glm::vec3 right = camera->getRight();

    glUniform1f(fovLocation, camera->getFov());
    glUniform3f(camPosLocation, camPos.x, camPos.y, camPos.z);
    glUniform3f(forwardsLocation, forwards.x, forwards.y, forwards.z);
    glUniform3f(upLocation, up.x, up.y, up.z);
    glUniform3f(rightLocation, right.x, right.y, right.z);
    
    // Grid Uniforms
    glUniform3f(gridMinLoc, gridParams.min.x, gridParams.min.y, gridParams.min.z);
    glUniform3f(gridMaxLoc, gridParams.max.x, gridParams.max.y, gridParams.max.z);
    glUniform3i(gridResLoc, gridParams.resolution.x, gridParams.resolution.y, gridParams.resolution.z);

    glUniform1i(glGetUniformLocation(rayTracingShader, "NUM_TRIANGLES"), totalTriangles);

    glBindImageTexture(0, screenTex, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);

    // Dispatch
    GLuint groups_x = (GLuint)ceil(width / 8.0f);
    GLuint groups_y = (GLuint)ceil(height / 4.0f);
    glDispatchCompute(groups_x, groups_y, 1);

    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

    // --- RENDER PASS ---
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(renderShader);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, screenTex);
    glUniform1i(glGetUniformLocation(renderShader, "screen"), 0);

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void endProgram() {
    glDeleteProgram(renderShader);
    glDeleteProgram(rayTracingShader);
    glDeleteProgram(updateBoidsShader);
    glDeleteProgram(boidsMeshShader);
    glfwTerminate();
}

int main() {
    // Initialization
    initOpenGL();
    initCamera();
    initShaders();
    initCpuGeometry();
    initTextures();
    initGpuGeometry();

    // Render Loop
    setUniforms();
    while (!glfwWindowShouldClose(window) && glfwGetKey(window, GLFW_KEY_ESCAPE) != GLFW_PRESS) {
        update(static_cast<float>(glfwGetTime()));
        render();
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    endProgram();
    return 0;
}
