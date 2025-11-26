#include "renderer/metal.hpp"
#include <objc/message.h>
#include <objc/runtime.h>

static void glfw_error_callback(int error, const char *description) {
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static void glfw_key_callback(GLFWwindow *window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    }
}

int main() {
    glfwSetErrorCallback(glfw_error_callback);

    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        return -1;
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    const int width = 1280;
    const int height = 720;
    GLFWwindow *window = glfwCreateWindow(width, height, "PBR Renderer - Metal", nullptr, nullptr);

    if (!window) {
        fprintf(stderr, "Failed to create GLFW window\n");
        glfwTerminate();
        return -1;
    }

    glfwSetKeyCallback(window, glfw_key_callback);

    // Initialize graphics context
    graphics_context ctx;
    if (!ctx.init(window)) {
        fprintf(stderr, "Failed to initialize graphics context\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    // Initialize PBR renderer
    pbr_renderer renderer{ctx};
    if (!renderer.init()) {
        fprintf(stderr, "Failed to initialize PBR renderer\n");
        ctx.deinit();
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    printf("Starting main loop (press ESC to exit)...\n");

    double last_time = glfwGetTime();
    double last_fps_time = last_time;
    int frame_count = 0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        double current_time = glfwGetTime();
        float delta_time = (float)(current_time - last_time);
        last_time = current_time;

        // FPS counter
        frame_count++;
        if (current_time - last_fps_time >= 1.0) {
            printf("FPS: %d\n", frame_count);
            frame_count = 0;
            last_fps_time = current_time;
        }

        // Render
        renderer.render(delta_time);
    }

    printf("Shutting down...\n");

    renderer.deinit();
    ctx.deinit();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
