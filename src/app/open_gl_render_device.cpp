#include "open_gl_render_device.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace dls::app {
namespace {
constexpr std::string_view vertex_shader = R"GLSL(
#version 460 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUv;
layout(location=2) in vec4 aColor;
layout(location=3) in float aMode;
out vec2 vUv;
out vec4 vColor;
out float vMode;
uniform vec2 uViewport;
void main() {
    vec2 ndc = vec2(aPos.x / uViewport.x * 2.0 - 1.0,
                    1.0 - aPos.y / uViewport.y * 2.0);
    gl_Position = vec4(ndc, 0.0, 1.0);
    vUv = aUv;
    vColor = aColor;
    vMode = aMode;
}
)GLSL";

constexpr std::string_view fragment_shader = R"GLSL(
#version 460 core
layout(binding=0) uniform sampler2D uUiFont;
layout(binding=1) uniform sampler2D uMonoFont;
in vec2 vUv;
in vec4 vColor;
in float vMode;
out vec4 fragColor;
void main() {
    if (vMode < 0.5) {
        fragColor = vColor;
        return;
    }
    float coverage = vMode < 1.5 ? texture(uUiFont, vUv).r : texture(uMonoFont, vUv).r;
    fragColor = vec4(vColor.rgb, vColor.a * coverage);
}
)GLSL";
}

OpenGlRenderDevice::OpenGlRenderDevice() {
    program_ = gl::compile_program(vertex_shader, fragment_shader);
    gl::CreateVertexArrays(1, &vao_);
    gl::CreateBuffers(1, &vbo_);
    gl::NamedBufferData(vbo_, static_cast<gl::GLsizeiptr>(sizeof(RenderVertex) * 6 * 65536), nullptr, gl::DYNAMIC_DRAW);

    gl::VertexArrayVertexBuffer(vao_, 0, vbo_, 0, static_cast<gl::GLsizei>(sizeof(RenderVertex)));
    gl::EnableVertexArrayAttrib(vao_, 0);
    gl::VertexArrayAttribFormat(vao_, 0, 2, gl::FLOAT, gl::FALSE_, static_cast<gl::GLuint>(offsetof(RenderVertex, x)));
    gl::VertexArrayAttribBinding(vao_, 0, 0);
    gl::EnableVertexArrayAttrib(vao_, 1);
    gl::VertexArrayAttribFormat(vao_, 1, 2, gl::FLOAT, gl::FALSE_, static_cast<gl::GLuint>(offsetof(RenderVertex, u)));
    gl::VertexArrayAttribBinding(vao_, 1, 0);
    gl::EnableVertexArrayAttrib(vao_, 2);
    gl::VertexArrayAttribFormat(vao_, 2, 4, gl::FLOAT, gl::FALSE_, static_cast<gl::GLuint>(offsetof(RenderVertex, r)));
    gl::VertexArrayAttribBinding(vao_, 2, 0);
    gl::EnableVertexArrayAttrib(vao_, 3);
    gl::VertexArrayAttribFormat(vao_, 3, 1, gl::FLOAT, gl::FALSE_, static_cast<gl::GLuint>(offsetof(RenderVertex, mode)));
    gl::VertexArrayAttribBinding(vao_, 3, 0);

    gl::ObjectLabel(gl::PROGRAM, program_, -1, "DLS 2D program");
    gl::ObjectLabel(gl::VERTEX_ARRAY, vao_, -1, "DLS 2D vertex array");
    gl::ObjectLabel(gl::BUFFER, vbo_, -1, "DLS 2D vertex buffer");
    viewport_uniform_ = gl::GetUniformLocation(program_, "uViewport");
    gl::Enable(gl::BLEND);
    gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
}

OpenGlRenderDevice::~OpenGlRenderDevice() {
    if (mono_texture_) gl::DeleteTextures(1, &mono_texture_);
    if (ui_texture_) gl::DeleteTextures(1, &ui_texture_);
    if (vbo_) gl::DeleteBuffers(1, &vbo_);
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
    if (program_) gl::DeleteProgram(program_);
}

void OpenGlRenderDevice::begin(int width, int height, UiColor clear) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
    gl::Viewport(0, 0, width_, height_);
    gl::ClearColor(clear.r, clear.g, clear.b, clear.a);
    gl::Clear(gl::COLOR_BUFFER_BIT);
}

gl::GLuint OpenGlRenderDevice::upload_font(const FontAtlas& atlas, const char* label) {
    if (!atlas.valid()) return 0;
    gl::GLuint texture{};
    gl::CreateTextures(gl::TEXTURE_2D, 1, &texture);
    constexpr int mip_levels = 12;
    gl::TextureStorage2D(texture, mip_levels, gl::R8, atlas.atlas_width(), atlas.atlas_height());
    gl::TextureSubImage2D(texture, 0, 0, 0, atlas.atlas_width(), atlas.atlas_height(), gl::RED, gl::UNSIGNED_BYTE, atlas.pixels().data());
    gl::GenerateTextureMipmap(texture);
    gl::TextureParameteri(texture, gl::TEXTURE_MIN_FILTER, gl::LINEAR_MIPMAP_LINEAR);
    gl::TextureParameteri(texture, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
    gl::TextureParameteri(texture, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
    gl::TextureParameteri(texture, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
    gl::ObjectLabel(gl::TEXTURE, texture, -1, label);
    return texture;
}

void OpenGlRenderDevice::draw(std::span<const RenderVertex> vertices,
                              const FontAtlas& ui_font,
                              const FontAtlas& mono_font) {
    if (vertices.empty()) return;
    if (uploaded_ui_ != &ui_font) {
        if (ui_texture_) gl::DeleteTextures(1, &ui_texture_);
        ui_texture_ = upload_font(ui_font, "DLS UI font atlas");
        uploaded_ui_ = &ui_font;
    }
    const FontAtlas& mono_effective = mono_font.valid() ? mono_font : ui_font;
    if (uploaded_mono_ != &mono_effective) {
        if (mono_texture_) gl::DeleteTextures(1, &mono_texture_);
        mono_texture_ = upload_font(mono_effective, "DLS mono font atlas");
        uploaded_mono_ = &mono_effective;
    }

    gl::UseProgram(program_);
    gl::ProgramUniform2f(program_, viewport_uniform_, static_cast<float>(width_), static_cast<float>(height_));
    gl::BindTextureUnit(0, ui_texture_);
    gl::BindTextureUnit(1, mono_texture_ ? mono_texture_ : ui_texture_);
    gl::NamedBufferData(vbo_, static_cast<gl::GLsizeiptr>(vertices.size_bytes()), vertices.data(), gl::DYNAMIC_DRAW);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::TRIANGLES, 0, static_cast<gl::GLsizei>(vertices.size()));
}

void OpenGlRenderDevice::finish() {}

} // namespace dls::app
