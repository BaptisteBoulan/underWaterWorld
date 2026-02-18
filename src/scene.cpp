#include "scene.h"
#include "noise/perlin.h"

float random_float() { return (float)rand() / RAND_MAX; }

Scene::Scene() : camera(nullptr), mc(nullptr), submarine(nullptr) {}

Scene::~Scene() {
    delete camera;
    delete mc;
    delete submarine;
}

void Scene::init() {
    // --- Init Camera ---
    camera = new Camera();
    camera->setPosition(initialCamPos);
    camera->setRotation(initialEulers);

    // --- Init Submarine ---
    submarine = new Sub("ressources/sub.obj");

    fieldSize = 128;
    std::cout<<"Generating field..."<<std::endl;
    field = generateField(fieldSize, fieldSize, fieldSize); 
    std::cout<<"Marching cubes..."<<std::endl;
    mc = new MarchingCubes(fieldSize, field);

    globalPositions.clear();
    globalIndices.clear();
    globalAlbedos.clear();
    globalSpeculars.clear();
    totalTriangles = 0;

    addEnvironmentToScene();
    addSubmarineToScene();

    numStaticVertices = (int)globalPositions.size();
    numStatictraingles = totalTriangles;

    std::cout<<"Loading boids..."<<std::endl;

    // 2. Boids
    for (int i = -10; i < 10; i += 2) {
        for (int j = 0; j < 40; j += 2) {
            for (int k = -10; k < 10; k += 2) {
                glm::vec3 randomVel = 5.0f * glm::normalize(glm::vec3(random_float() - 0.5f, random_float() - 0.5f, random_float() - 0.5f)) * 2.0f;
                Boid boid = Boid({
                    glm::vec4(i, j, k, 1.0f),
                    glm::vec4(randomVel, 0.0f),
                    glm::vec4(1.0f, 0, 0, 0),
                    glm::vec4(0, 1.0f, 0, 0)
                });

                boids.push_back(boid);

                int indexOffset = (int)globalPositions.size();
                // Simple boid representation (triangle)
                globalPositions.push_back(boid.position + 0.5f * boid.velocity);
                globalPositions.push_back(boid.position + 0.15f * boid.up);
                globalPositions.push_back(boid.position + 0.15f * boid.right);
                globalPositions.push_back(boid.position - 0.15f * boid.up);
                globalPositions.push_back(boid.position - 0.15f * boid.right);

                globalIndices.push_back(glm::ivec4(
                    indexOffset, indexOffset + 1, indexOffset + 2, 0
                ));
                globalIndices.push_back(glm::ivec4(
                    indexOffset, indexOffset + 2, indexOffset + 3, 0
                ));
                globalIndices.push_back(glm::ivec4(
                    indexOffset, indexOffset + 3, indexOffset + 4, 0
                ));
                globalIndices.push_back(glm::ivec4(
                    indexOffset, indexOffset + 4, indexOffset + 1, 0
                ));

                globalAlbedos.push_back(glm::vec4(1.0f));
                globalSpeculars.push_back(glm::vec4(0.0f));

                totalTriangles += 5;
            }
        }
    }

    int numBoids = (int)boids.size();
    numBoidsGroups = (numBoids + 255) / 256;

    

    std::cout << "Boids Loaded: " << numBoids << " boids." << std::endl;
    std::cout << "Scene Loaded: " << totalTriangles << " triangles, " << globalPositions.size() << " vertices." << std::endl;
}

void Scene::addEnvironmentToScene() {
    std::vector<glm::vec3> m_positions = mc->getPositions();
    std::vector<glm::ivec3> m_indices = mc->getIndices();
    glm::vec3 m_albedo(1.0f, 0.5f, 0.0f);
    glm::vec3 m_specular(0.0f);

    int indexOffset = (int)globalPositions.size();

    for (const auto& pos : m_positions) {
        glm::vec3 newPos = 100.0f * pos;
        globalPositions.push_back(glm::vec4(newPos, 1.0f));
    }

    for (const auto& idx : m_indices) {
        globalIndices.push_back(glm::ivec4(
            idx.x + indexOffset,
            idx.y + indexOffset,
            idx.z + indexOffset,
            0
        ));
        globalAlbedos.push_back(glm::vec4(m_albedo, 0.0f));
        globalSpeculars.push_back(glm::vec4(m_specular, 0.0f));
        totalTriangles++;
    }
}

void Scene::addSubmarineToScene() {
    if (!submarine) return;
    
    submarineVertexOffset = (int)globalPositions.size();
    std::vector<glm::vec4> m_positions = submarine->getTransformedPositions();
    std::vector<glm::ivec3> m_indices = submarine->getIndices();
    glm::vec3 m_albedo(1.0f, 1.0f, 0.0f);
    glm::vec3 m_specular(0.2f);

    for (const auto& pos : m_positions) {
        globalPositions.push_back(pos);
    }

    for (const auto& idx : m_indices) {
        globalIndices.push_back(glm::ivec4(
            idx.x + submarineVertexOffset,
            idx.y + submarineVertexOffset,
            idx.z + submarineVertexOffset,
            0
        ));
        globalAlbedos.push_back(glm::vec4(m_albedo, 0.0f));
        globalSpeculars.push_back(glm::vec4(m_specular, 0.0f));
        totalTriangles++;
    }
}

bool Scene::isInsideObstacle(const glm::vec3& pos) {
    // Inverse scaling (from 100.0f back to 0..size range)
    glm::vec3 samplePos = pos / 100.0f;
    
    int x = (int)floor(samplePos.x);
    int y = (int)floor(samplePos.y);
    int z = (int)floor(samplePos.z);

    if (x < 0 || x >= fieldSize - 1 || y < 0 || y >= fieldSize - 1 || z < 0 || z >= fieldSize - 1) {
        return false;
    }

    // Simple point sample (threshold is 0.0)
    float val = field[x + fieldSize * (y + fieldSize * z)];
    return val > 0.0f; 
}

void Scene::updateSubmarine(GLFWwindow* window, float dt) {
    if (!submarine) return;

    // 1. Basic Movement & Constraints
    submarine->update(window, dt);

    // Force Underwater (Max Y = 40)
    if (submarine->position.y > 40.0f) {
        submarine->position.y = 40.0f;
    }

    // 2. Obstacle Avoidance
    // Cast a few "rays" forward to check for obstacles
    glm::mat4 rot = glm::rotate(glm::mat4(1.0f), submarine->rotation.y, glm::vec3(0, 1, 0));
    rot = glm::rotate(rot, submarine->rotation.x, glm::vec3(1, 0, 0));
    rot = glm::rotate(rot, submarine->rotation.z, glm::vec3(0, 0, 1));
    
    glm::vec3 forward = glm::vec3(rot * glm::vec4(0, 0, 1, 0));
    glm::vec3 up = glm::vec3(rot * glm::vec4(0, 1, 0, 0));
    glm::vec3 right = glm::vec3(rot * glm::vec4(1, 0, 0, 0));

    float checkDist = 10.0f;
    float steerStrength = 2.0f * dt;

    // Check forward, slightly up, down, left, right
    std::vector<glm::vec3> dirs = {
        forward,
        glm::normalize(forward + 0.2f * up),
        glm::normalize(forward - 0.2f * up),
        glm::normalize(forward + 0.2f * right),
        glm::normalize(forward - 0.2f * right)
    };

    bool hit = false;
    for (const auto& d : dirs) {
        if (isInsideObstacle(submarine->position + d * checkDist)) {
            hit = true;
            break;
        }
    }

    if (hit) {
        // Simple steering: try to pitch up and yaw right to avoid
        // In a real system, we'd check which direction is clear
        submarine->rotation.x += steerStrength; 
        submarine->rotation.y += steerStrength;
    }
}

void Scene::updateCamera(GLFWwindow* window, float dt) {
    if(camera && submarine) {
        glm::mat4 rot = glm::mat4(1.0f);
        rot = glm::rotate(glm::mat4(1.0f), submarine->rotation.y, glm::vec3(0, 1, 0));
        rot = glm::rotate(rot, submarine->rotation.x, glm::vec3(1, 0, 0));
        glm::vec3 localOffset = glm::vec3(0.0f, 3.0f, -10.0f); 

        glm::vec3 rotatedOffset = glm::vec3(rot * glm::vec4(localOffset, 0.0f));

        camera->setPosition(submarine->position + rotatedOffset);
        
        glm::vec3 newCamRot = submarine->rotation;
        newCamRot.x *= -1;
        newCamRot.z = 0;
        camera->setRotation(newCamRot);
    }
}