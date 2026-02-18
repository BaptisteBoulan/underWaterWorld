#include "scene.h"
#include "noise/perlin.h"

float random_float() { return (float)rand() / RAND_MAX; }

Scene::Scene() : camera(nullptr), mc(nullptr) {}

Scene::~Scene() {
    delete camera;
    delete mc;
}

void Scene::init() {
    // --- Init Camera ---
    camera = new Camera();
    camera->setPosition(initialCamPos);
    camera->setRotation(initialEulers);

    int size = 128;
    std::cout<<"Generating field..."<<std::endl;
    std::vector<float> field = generateField(size, size, size); 
    std::cout<<"Marching cubes..."<<std::endl;
    mc = new MarchingCubes(size, field);

    globalPositions.clear();
    globalIndices.clear();
    globalAlbedos.clear();
    globalSpeculars.clear();
    totalTriangles = 0;

    addMeshToScene();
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
                globalSpeculars.push_back(glm::vec4(1.0f));

                totalTriangles += 5;
            }
        }
    }

    int numBoids = (int)boids.size();
    numBoidsGroups = (numBoids + 255) / 256;

    

    std::cout << "Boids Loaded: " << numBoids << " boids." << std::endl;
    std::cout << "Scene Loaded: " << totalTriangles << " triangles, " << globalPositions.size() << " vertices." << std::endl;
}

void Scene::addMeshToScene() {
    std::vector<glm::vec3> m_positions = mc->getPositions();
    std::vector<glm::ivec3> m_indices = mc->getIndices();
    glm::vec3 m_albedo(1.0f, 0.5f, 0.0f);
    glm::vec3 m_specular(0.3f);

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

void Scene::updateCamera(GLFWwindow* window, float dt) {
    if(camera) {
        camera->moveCamera(window, dt);
        camera->rotateCamera(window);
    }
}