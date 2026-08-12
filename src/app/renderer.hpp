#pragma once

#include "dls/model.hpp"
#include "font.hpp"
#include "render_device.hpp"

#include <string_view>
#include <vector>

namespace dls::app {

class Renderer2D {
public:
    Renderer2D();
    explicit Renderer2D(RenderDevice& device);
    Renderer2D(const Renderer2D&) = delete;
    Renderer2D& operator=(const Renderer2D&) = delete;

    void set_device(RenderDevice& device) noexcept { device_ = &device; }
    [[nodiscard]] bool has_device() const noexcept { return device_ != nullptr; }

    void begin(int width, int height);
    void rect(float x, float y, float w, float h, UiColor color);
    void rect_outline(float x, float y, float w, float h, float thickness, UiColor color);
    void rounded_rect(float x, float y, float w, float h, float radius, UiColor color);
    void rounded_rect_outline(float x, float y, float w, float h, float radius, float thickness, UiColor color);
    void line(float x0, float y0, float x1, float y1, float thickness, UiColor color);
    void bezier(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float thickness, UiColor color, int segments = 0);
    void circle(float cx, float cy, float radius, UiColor color, int segments = 24);
    void circle_outline(float cx, float cy, float radius, float thickness, UiColor color, int segments = 32);
    void text(float x, float y, std::string_view text, float scale, UiColor color, FontFace face = FontFace::Ui);
    void text_mono(float x, float y, std::string_view text, float scale, UiColor color) {
        this->text(x, y, text, scale, color, FontFace::Mono);
    }
    [[nodiscard]] float text_width(std::string_view text, float scale, FontFace face = FontFace::Ui) const;
    [[nodiscard]] float text_height(float scale, FontFace face = FontFace::Ui) const noexcept;
    [[nodiscard]] std::string_view ui_font_name() const noexcept { return ui_font_.source_name(); }
    void flush();

private:
    std::vector<RenderVertex> vertices_;
    FontAtlas ui_font_;
    FontAtlas mono_font_;
    RenderDevice* device_{};
    int width_{};
    int height_{};

    void triangle(float ax, float ay, float bx, float by, float cx, float cy, UiColor color);
    void textured_quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, UiColor color, float mode);
    void fallback_glyph(float x, float y, char c, float scale, UiColor color);
    void arc(float cx, float cy, float radius, float a0, float a1, float thickness, UiColor color, int segments);
};

} // namespace dls::app
