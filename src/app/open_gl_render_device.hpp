#pragma once

#include "gl.hpp"
#include "render_device.hpp"

namespace dls::app {

class OpenGlRenderDevice final : public RenderDevice {
public:
    OpenGlRenderDevice();
    ~OpenGlRenderDevice() override;
    OpenGlRenderDevice(const OpenGlRenderDevice&) = delete;
    OpenGlRenderDevice& operator=(const OpenGlRenderDevice&) = delete;

    void begin(int width, int height, UiColor clear) override;
    void draw(std::span<const RenderVertex> vertices,
              const FontAtlas& ui_font,
              const FontAtlas& mono_font) override;
    void finish() override;

private:
    gl::GLuint program_{};
    gl::GLuint vao_{};
    gl::GLuint vbo_{};
    gl::GLuint ui_texture_{};
    gl::GLuint mono_texture_{};
    gl::GLint viewport_uniform_{};
    int width_{1};
    int height_{1};
    const FontAtlas* uploaded_ui_{};
    const FontAtlas* uploaded_mono_{};

    static gl::GLuint upload_font(const FontAtlas& atlas, const char* label);
};

} // namespace dls::app
