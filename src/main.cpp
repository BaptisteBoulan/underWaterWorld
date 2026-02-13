#include "config.h"
#include "shader.h"
#include "camera.h"
#include "mesh.h"
#include "geometry/marchingCubes.h"
#include "noise/perlin.h"

GLFWwindow *window;

// Shaders
GLuint renderShader;
GLuint computeShader;

// Textures
GLuint screenTex;

// VAO
GLuint VAO, VBO_pos, VBO_uvs, EBO;

// SSBOS
GLuint trianglesSSBO, positionsSSBO, albedosSSBO, specularSSBO;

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
glm::vec3 initialCamPos = glm::vec3(5, 0, 0);
glm::vec3 initialEulers = glm::vec3(0, 0, 0);

// Scene
Mesh * bottomWall;
Mesh * topWall;
Mesh * leftWall;
Mesh * rightWall;
Mesh * backWall;

// Marching Cubes
MarchingCubes * mc;
Mesh * mcMesh;

// Uniform locations
GLuint fovLocation;
GLuint camPosLocation;
GLuint forwardsLocation;
GLuint upLocation;
GLuint rightLocation;
GLuint trianglesLocation;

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

    computeShader = createShaderProgram({
        {"shaders/compute.glsl", ShaderType::COMPUTE},
    });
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

    // Calculate the index offset based on vertices already in the buffer
    int indexOffset = globalPositions.size();

    // 1. Add Vertices (converted to vec4 for alignment)
    for (const auto& pos : m_positions) {
        globalPositions.push_back(glm::vec4(pos, 1.0f));
    }

    // 2. Add Triangles (Indices + Materials)
    for (const auto& idx : m_indices) {
        // Offset indices by the current vertex count
        globalIndices.push_back(glm::ivec4(
            idx.x + indexOffset, 
            idx.y + indexOffset, 
            idx.z + indexOffset, 
            0 // padding
        ));

        // Add material data per triangle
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
    // bottomWall (white)
    bottomWall = new Mesh(MeshType::PLANE, glm::vec3(0.8f), glm::vec3(0));
    bottomWall->setPosition(glm::vec3(-5,-5,0));
    bottomWall->setEulers(glm::vec3(0,0,0));
    bottomWall->setScale(glm::vec3(10));
    bottomWall->applyTransforms();

    // Left wall (red)
    leftWall = new Mesh(MeshType::PLANE, glm::vec3(0.8f, 0.1f, 0.1f), glm::vec3(0));
    leftWall->setPosition(glm::vec3(-5, 0, -5));
    leftWall->setEulers(glm::vec3(M_PI/2, 0, 0));
    leftWall->setScale(glm::vec3(10));
    leftWall->applyTransforms();

    // Right wall (green)
    rightWall = new Mesh(MeshType::PLANE, glm::vec3(0.1f, 0.8f, 0.1f), glm::vec3(0));
    rightWall->setPosition(glm::vec3(-5, 0, 5));
    rightWall->setEulers(glm::vec3(M_PI/2, 0, 0));
    rightWall->setScale(glm::vec3(10));
    rightWall->applyTransforms();

    // Back wall (white)
    backWall = new Mesh(MeshType::PLANE, glm::vec3(0.8f), glm::vec3(0));
    backWall->setPosition(glm::vec3(-10, 0, 0));
    backWall->setEulers(glm::vec3(0, 0, M_PI/2));
    backWall->setScale(glm::vec3(10));
    backWall->applyTransforms();

    // topWall (gray)
    topWall = new Mesh(MeshType::PLANE, glm::vec3(0.2f), glm::vec3(0));
    topWall->setPosition(glm::vec3(-5, 5, 0));
    topWall->setEulers(glm::vec3(M_PI, 0, 0));
    topWall->setScale(glm::vec3(10));
    topWall->applyTransforms();

    // Marching Cubes
    int size = 16;
    std::vector<float> field = generateField(size, size, size);
    mc = new MarchingCubes(size, field);
    mcMesh = new Mesh(mc->getPositions(), mc->getIndices());
    mcMesh->setPosition(glm::vec3(0, 0, 0));
    mcMesh->setEulers(glm::vec3(0, 0, 0));
    mcMesh->setScale(glm::vec3(1));
    mcMesh->applyTransforms();

    std::cout<<mcMesh->getIndices().size()<<std::endl;

    globalPositions.clear();
    globalIndices.clear();
    globalAlbedos.clear();
    globalSpeculars.clear();
    totalTriangles = 0;

    std::vector<Mesh*> meshes = {bottomWall, topWall, rightWall, leftWall, backWall, mcMesh};
    
    for (auto mesh : meshes) {
        addMeshToScene(mesh);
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
    
    // 1. Triangle Indices SSBO (Binding 1)
    glGenBuffers(1, &trianglesSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, trianglesSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalIndices.size() * sizeof(glm::ivec4), globalIndices.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, trianglesSSBO);

    // 2. Vertex Positions SSBO (Binding 2)
    glGenBuffers(1, &positionsSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, positionsSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalPositions.size() * sizeof(glm::vec4), globalPositions.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, positionsSSBO);

    // 3. Albedo SSBO (Binding 3)
    glGenBuffers(1, &albedosSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, albedosSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalAlbedos.size() * sizeof(glm::vec4), globalAlbedos.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, albedosSSBO);
    
    // 4. Albedo SSBO (Binding 4)
    glGenBuffers(1, &specularSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, specularSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, globalSpeculars.size() * sizeof(glm::vec4), globalSpeculars.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, specularSSBO);
    
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0); // Unbind
}

void getLocations() {
    fovLocation = glGetUniformLocation(computeShader, "FOV");
    camPosLocation = glGetUniformLocation(computeShader, "camPos");
    forwardsLocation = glGetUniformLocation(computeShader, "forwards");
    upLocation = glGetUniformLocation(computeShader, "up");
    rightLocation = glGetUniformLocation(computeShader, "right");
    trianglesLocation = glGetUniformLocation(computeShader, "triangles");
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
}



void render() {
    // --- COMPUTE PASS ---
    glUseProgram(computeShader);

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
    
    // IMPORTANT: Send the triangle count
    glUniform1i(glGetUniformLocation(computeShader, "NUM_TRIANGLES"), totalTriangles);

    // Note: No need to bind SSBOs here every frame if they are static and bound via glBindBufferBase in Init.
    // If you change buffers dynamically, bind them here.

    // Bind image for writing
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
    glDeleteProgram(computeShader);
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
    getLocations();
    while (!glfwWindowShouldClose(window) && glfwGetKey(window, GLFW_KEY_ESCAPE) != GLFW_PRESS) {
        update(static_cast<float>(glfwGetTime()));
        render();
        glfwSwapBuffers(window);
        glfwPollEvents();
        // glfwSwapInterval(1);
    }

    // Terminate
    endProgram();
    return 0;
}
