#include "dls/project.hpp"
#include "editor.hpp"
#include "gl.hpp"
#include "open_gl_render_device.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <exception>
#include <iostream>
#include <memory>
#include <string>

namespace {
void glfw_error(int code, const char* message) {
    std::cerr << "GLFW " << code << ": " << message << '\n';
}
}

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            std::cerr << "usage: dls <project-directory> [chip-name]\n";
            return 2;
        }

        glfwSetErrorCallback(glfw_error);
        if (!glfwInit()) return 1;

        // The renderer requires an OpenGL 4.6 Core context.
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

        GLFWwindow* window = glfwCreateWindow(1440, 900, "DLS++ — OpenGL 4.6", nullptr, nullptr);
        if (!window) {
            std::cerr << "Could not create an OpenGL 4.6 core context.\n";
            glfwTerminate();
            return 1;
        }

        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);
        dls::gl::load(reinterpret_cast<dls::gl::Loader>(glfwGetProcAddress));
        dls::gl::enable_debug_output();

        std::cout << "OpenGL: " << dls::gl::version_string() << '\n'
                  << "GLSL:   " << dls::gl::shading_language_version_string() << '\n';

        auto project = dls::Project::load(argv[1]);
        std::string chip = argc >= 3 ? argv[2] : std::string{};
        auto render_device = std::make_unique<dls::app::OpenGlRenderDevice>();
        auto editor = std::make_unique<dls::app::Editor>(window, std::move(project), std::move(chip), *render_device);

        glfwSetWindowUserPointer(window, editor.get());
        glfwSetCharCallback(window, [](GLFWwindow* w, unsigned int cp) {
            static_cast<dls::app::Editor*>(glfwGetWindowUserPointer(w))->on_char(cp);
        });
        glfwSetScrollCallback(window, [](GLFWwindow* w, double, double y) {
            static_cast<dls::app::Editor*>(glfwGetWindowUserPointer(w))->on_scroll(y);
        });

        double previous = glfwGetTime();
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            const double now = glfwGetTime();
            editor->frame(std::min(now - previous, 0.1));
            previous = now;
            glfwSwapBuffers(window);
        }

        editor.reset();
        render_device.reset();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << '\n';
        glfwTerminate();
        return 1;
    }
}
