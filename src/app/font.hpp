#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dls::app {

struct FontGlyph {
    float advance{};
    float bearing_x{};
    float bearing_y{};
    float width{};
    float height{};
    float u0{};
    float v0{};
    float u1{};
    float v1{};
    bool present{};
};

// CPU-side font atlas.  It deliberately has no OpenGL dependency so the same
// glyph metrics and coverage pixels are used by both the real GL renderer and
// the headless software renderer used by visual tests.
class FontAtlas {
public:
    static constexpr std::uint32_t max_codepoint = 0x2014U;
    [[nodiscard]] bool load_ui();
    [[nodiscard]] bool load_mono();
    [[nodiscard]] bool valid() const noexcept { return !pixels_.empty(); }

    [[nodiscard]] const FontGlyph& glyph(std::uint32_t codepoint) const noexcept {
        static const FontGlyph missing{};
        return codepoint <= max_codepoint ? glyphs_[codepoint] : missing;
    }
    [[nodiscard]] float raster_height() const noexcept { return raster_height_; }
    [[nodiscard]] float line_height() const noexcept { return line_height_; }
    [[nodiscard]] float ascent() const noexcept { return ascent_; }
    [[nodiscard]] float descent() const noexcept { return descent_; }
    [[nodiscard]] std::string_view source_name() const noexcept { return source_name_; }

    [[nodiscard]] int atlas_width() const noexcept { return atlas_width_; }
    [[nodiscard]] int atlas_height() const noexcept { return atlas_height_; }
    [[nodiscard]] const std::vector<std::uint8_t>& pixels() const noexcept { return pixels_; }

private:
    std::array<FontGlyph, max_codepoint + 1U> glyphs_{};
    std::vector<std::uint8_t> pixels_;
    int atlas_width_{};
    int atlas_height_{};
    float raster_height_{64.0F};
    float line_height_{72.0F};
    float ascent_{52.0F};
    float descent_{12.0F};
    std::string source_name_;

    [[nodiscard]] bool load(bool mono);
};

} // namespace dls::app
