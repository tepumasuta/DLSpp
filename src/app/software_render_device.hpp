#pragma once

#include "render_device.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace dls::app {

class SoftwareRenderDevice final : public RenderDevice {
public:
    void begin(int width, int height, UiColor clear) override;
    void draw(std::span<const RenderVertex> vertices,
              const FontAtlas& ui_font,
              const FontAtlas& mono_font) override;
    void finish() override {}

    [[nodiscard]] int width() const noexcept { return width_; }
    [[nodiscard]] int height() const noexcept { return height_; }
    [[nodiscard]] const std::vector<std::uint8_t>& rgba() const noexcept { return rgba_; }

    void save_png(const std::filesystem::path& path) const;

private:
    int width_{};
    int height_{};
    std::vector<std::uint8_t> rgba_;

    void raster_triangle(const RenderVertex& a, const RenderVertex& b, const RenderVertex& c,
                         const FontAtlas& ui_font, const FontAtlas& mono_font);
    [[nodiscard]] static float sample_font(const FontAtlas& atlas, float u, float v);
    void blend_pixel(int x, int y, float r, float g, float b, float a);
};

} // namespace dls::app
