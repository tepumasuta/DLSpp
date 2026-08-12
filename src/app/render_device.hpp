#pragma once

#include "font.hpp"

#include <cstdint>
#include <span>

namespace dls::app {

struct UiColor { float r{}, g{}, b{}, a{1.0F}; };

enum class FontFace { Ui, Mono };

struct RenderVertex {
    float x{}, y{};
    float u{}, v{};
    float r{}, g{}, b{}, a{};
    float mode{};
};

class RenderDevice {
public:
    virtual ~RenderDevice() = default;
    virtual void begin(int width, int height, UiColor clear) = 0;
    virtual void draw(std::span<const RenderVertex> vertices,
                      const FontAtlas& ui_font,
                      const FontAtlas& mono_font) = 0;
    virtual void finish() = 0;
};

} // namespace dls::app
