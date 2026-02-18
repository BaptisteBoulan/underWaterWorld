#include "render.h"
#include "scene.h"

int main() {
    const int WIDTH = 800;
    const int HEIGHT = 600;

    // 1. Setup Renderer (Window & GL Context)
    Renderer renderer(WIDTH, HEIGHT);
    if (!renderer.initWindow()) {
        return -1;
    }
    renderer.initGL();

    // 2. Setup Scene (Geometry & Boids)
    Scene scene;
    scene.init();

    // 3. Upload Scene to GPU
    renderer.loadSceneData(scene);

    // 4. Main Loop
    float lastTime = 0.0f;
    float timeAccumulator = 0.0f;
    int frameAccumulator = 0;

    while (!renderer.shouldClose()) {
        float currentTime = (float)glfwGetTime();
        float dt = currentTime - lastTime;
        
        // FPS Counter Logic
        timeAccumulator += dt;
        frameAccumulator++;
        if (timeAccumulator >= 1.0f) {
            renderer.updateWindowTitle((float)frameAccumulator);
            frameAccumulator = 0;
            timeAccumulator -= 1.0f;
        }
        lastTime = currentTime;

        // Logic Update (Camera inputs, Boid Compute)
        scene.updateCamera(renderer.getWindow(), dt);
        renderer.update(dt, scene);

        // Render
        renderer.render(scene);

        renderer.swapBuffers();
        renderer.pollEvents();
    }

    return 0;
}