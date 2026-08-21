#include "gl.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace dls::gl {

void (*Viewport)(GLint, GLint, GLsizei, GLsizei){};
void (*ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat){};
void (*Clear)(GLenum){};
void (*Enable)(GLenum){};
void (*BlendFunc)(GLenum, GLenum){};
const GLubyte* (*GetString)(GLenum){};
GLuint (*CreateShader)(GLenum){};
void (*ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*){};
void (*CompileShader)(GLuint){};
void (*GetShaderiv)(GLuint, GLenum, GLint*){};
void (*GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*){};
void (*DeleteShader)(GLuint){};
GLuint (*CreateProgram)(){};
void (*AttachShader)(GLuint, GLuint){};
void (*LinkProgram)(GLuint){};
void (*GetProgramiv)(GLuint, GLenum, GLint*){};
void (*GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*){};
void (*DeleteProgram)(GLuint){};
void (*UseProgram)(GLuint){};
void (*CreateVertexArrays)(GLsizei, GLuint*){};
void (*BindVertexArray)(GLuint){};
void (*DeleteVertexArrays)(GLsizei, const GLuint*){};
void (*CreateBuffers)(GLsizei, GLuint*){};
void (*NamedBufferData)(GLuint, GLsizeiptr, const void*, GLenum){};
void (*DeleteBuffers)(GLsizei, const GLuint*){};
void (*VertexArrayVertexBuffer)(GLuint, GLuint, GLuint, GLintptr, GLsizei){};
void (*EnableVertexArrayAttrib)(GLuint, GLuint){};
void (*VertexArrayAttribFormat)(GLuint, GLuint, GLint, GLenum, GLboolean, GLuint){};
void (*VertexArrayAttribBinding)(GLuint, GLuint, GLuint){};
GLint (*GetUniformLocation)(GLuint, const GLchar*){};
void (*ProgramUniform2f)(GLuint, GLint, GLfloat, GLfloat){};
void (*DrawArrays)(GLenum, GLint, GLsizei){};
void (*DebugMessageCallback)(DebugProc, const void*){};
void (*DebugMessageControl)(GLenum, GLenum, GLenum, GLsizei, const GLuint*, GLboolean){};
void (*ObjectLabel)(GLenum, GLuint, GLsizei, const GLchar*){};
void (*CreateTextures)(GLenum, GLsizei, GLuint*){};
void (*TextureStorage2D)(GLuint, GLsizei, GLenum, GLsizei, GLsizei){};
void (*TextureSubImage2D)(GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*){};
void (*TextureParameteri)(GLuint, GLenum, GLint){};
void (*GenerateTextureMipmap)(GLuint){};
void (*DeleteTextures)(GLsizei, const GLuint*){};
void (*BindTextureUnit)(GLuint, GLuint){};

namespace {

class ShaderHandle {
public:
    explicit ShaderHandle(GLuint value) noexcept : value_(value) {}
    ~ShaderHandle() {
        if (value_) DeleteShader(value_);
    }

    ShaderHandle(const ShaderHandle&) = delete;
    ShaderHandle& operator=(const ShaderHandle&) = delete;

    [[nodiscard]] GLuint get() const noexcept { return value_; }
    [[nodiscard]] GLuint release() noexcept { return std::exchange(value_, 0); }

private:
    GLuint value_{};
};

class ProgramHandle {
public:
    explicit ProgramHandle(GLuint value) noexcept : value_(value) {}
    ~ProgramHandle() {
        if (value_) DeleteProgram(value_);
    }

    ProgramHandle(const ProgramHandle&) = delete;
    ProgramHandle& operator=(const ProgramHandle&) = delete;

    [[nodiscard]] GLuint get() const noexcept { return value_; }
    [[nodiscard]] GLuint release() noexcept { return std::exchange(value_, 0); }

private:
    GLuint value_{};
};

template<class T>
void load_one(T& out, Loader loader, const char* name) {
    out = reinterpret_cast<T>(loader(name));
    if (!out) throw std::runtime_error(std::string("OpenGL 4.6 function missing: ") + name);
}

GLuint compile_shader(GLenum type, std::string_view source) {
    ShaderHandle shader{CreateShader(type)};
    if (!shader.get()) throw std::runtime_error("OpenGL could not create shader");

    const GLchar* src = source.data();
    const GLint length = static_cast<GLint>(source.size());
    ShaderSource(shader.get(), 1, &src, &length);
    CompileShader(shader.get());

    GLint ok{};
    GetShaderiv(shader.get(), COMPILE_STATUS, &ok);
    if (!ok) {
        std::string log(4096, '\0');
        GLsizei used{};
        GetShaderInfoLog(shader.get(), static_cast<GLsizei>(log.size()), &used, log.data());
        log.resize(static_cast<std::size_t>(used));
        throw std::runtime_error("OpenGL shader compile failed: " + log);
    }
    return shader.release();
}

void debug_message(
    GLenum source,
    GLenum type,
    GLuint id,
    GLenum severity,
    GLsizei,
    const GLchar* message,
    const void*
) {
    std::cerr << "OpenGL debug: source=0x" << std::hex << source
              << " type=0x" << type
              << " severity=0x" << severity
              << " id=" << std::dec << id
              << ": " << (message ? message : "") << '\n';
}

std::string_view gl_string(GLenum name) {
    const auto* value = GetString(name);
    if (!value) return {};
    return reinterpret_cast<const char*>(value);
}

} // namespace

void load(Loader loader) {
#define DLS_GL_LOAD(name) load_one(name, loader, "gl" #name)
    DLS_GL_LOAD(Viewport);
    DLS_GL_LOAD(ClearColor);
    DLS_GL_LOAD(Clear);
    DLS_GL_LOAD(Enable);
    DLS_GL_LOAD(BlendFunc);
    DLS_GL_LOAD(GetString);

    DLS_GL_LOAD(CreateShader);
    DLS_GL_LOAD(ShaderSource);
    DLS_GL_LOAD(CompileShader);
    DLS_GL_LOAD(GetShaderiv);
    DLS_GL_LOAD(GetShaderInfoLog);
    DLS_GL_LOAD(DeleteShader);
    DLS_GL_LOAD(CreateProgram);
    DLS_GL_LOAD(AttachShader);
    DLS_GL_LOAD(LinkProgram);
    DLS_GL_LOAD(GetProgramiv);
    DLS_GL_LOAD(GetProgramInfoLog);
    DLS_GL_LOAD(DeleteProgram);
    DLS_GL_LOAD(UseProgram);

    DLS_GL_LOAD(CreateVertexArrays);
    DLS_GL_LOAD(BindVertexArray);
    DLS_GL_LOAD(DeleteVertexArrays);
    DLS_GL_LOAD(CreateBuffers);
    DLS_GL_LOAD(NamedBufferData);
    DLS_GL_LOAD(DeleteBuffers);
    DLS_GL_LOAD(VertexArrayVertexBuffer);
    DLS_GL_LOAD(EnableVertexArrayAttrib);
    DLS_GL_LOAD(VertexArrayAttribFormat);
    DLS_GL_LOAD(VertexArrayAttribBinding);

    DLS_GL_LOAD(GetUniformLocation);
    DLS_GL_LOAD(ProgramUniform2f);
    DLS_GL_LOAD(DrawArrays);

    DLS_GL_LOAD(DebugMessageCallback);
    DLS_GL_LOAD(DebugMessageControl);
    DLS_GL_LOAD(ObjectLabel);
    DLS_GL_LOAD(CreateTextures);
    DLS_GL_LOAD(TextureStorage2D);
    DLS_GL_LOAD(TextureSubImage2D);
    DLS_GL_LOAD(TextureParameteri);
    DLS_GL_LOAD(GenerateTextureMipmap);
    DLS_GL_LOAD(DeleteTextures);
    DLS_GL_LOAD(BindTextureUnit);
#undef DLS_GL_LOAD
}

void enable_debug_output() {
    Enable(DEBUG_OUTPUT);
    Enable(DEBUG_OUTPUT_SYNCHRONOUS);
    DebugMessageCallback(debug_message, nullptr);
    DebugMessageControl(DONT_CARE, DONT_CARE, DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, FALSE_);
}

std::string_view version_string() {
    return gl_string(VERSION);
}

std::string_view shading_language_version_string() {
    return gl_string(SHADING_LANGUAGE_VERSION);
}

GLuint compile_program(std::string_view vertex_source, std::string_view fragment_source) {
    ShaderHandle vertex_shader{compile_shader(VERTEX_SHADER, vertex_source)};
    ShaderHandle fragment_shader{compile_shader(FRAGMENT_SHADER, fragment_source)};
    ProgramHandle program{CreateProgram()};
    if (!program.get()) throw std::runtime_error("OpenGL could not create program");

    AttachShader(program.get(), vertex_shader.get());
    AttachShader(program.get(), fragment_shader.get());
    LinkProgram(program.get());

    GLint ok{};
    GetProgramiv(program.get(), LINK_STATUS, &ok);
    if (!ok) {
        std::string log(4096, '\0');
        GLsizei used{};
        GetProgramInfoLog(program.get(), static_cast<GLsizei>(log.size()), &used, log.data());
        log.resize(static_cast<std::size_t>(used));
        throw std::runtime_error("OpenGL program link failed: " + log);
    }
    return program.release();
}

} // namespace dls::gl
