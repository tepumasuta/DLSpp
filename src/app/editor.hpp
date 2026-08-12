#pragma once

#include "dls/project.hpp"
#include "renderer.hpp"
#include "render_device.hpp"

#include <string>

struct GLFWwindow;

namespace dls::app {

class Editor {
public:
    Editor(GLFWwindow* window, Project project, std::string initial_chip, RenderDevice& render_device);
    void frame(double dt);
    void on_char(unsigned int) {}
    void on_scroll(double yoffset);

private:
    struct Camera { float x{}, y{}, zoom{56.0F}; };

    GLFWwindow* window_{};
    Project project_;
    std::string current_chip_name_;
    const ChipDescription* chip_{};
    Renderer2D renderer_;
    Camera camera_{};
    double scroll_delta_{};
    double cursor_x_{};
    double cursor_y_{};
    double previous_cursor_x_{};
    double previous_cursor_y_{};
    bool previous_mmb_{};

    [[nodiscard]] const ChipDescription* type_description(std::string_view name) const;
    [[nodiscard]] Vec2 world_to_screen(Vec2 world) const;
    [[nodiscard]] Vec2 pin_world(PinAddress address) const;
    void draw();
    void draw_grid(int width, int height);
    void draw_wire(const WireDescription& wire);
    void draw_subchip(const SubChipDescription& sub);
    void draw_root_pin(const PinDescription& pin);
};

} // namespace dls::app
