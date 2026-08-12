#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace dls::gl {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;
using GLboolean = unsigned char;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using Proc = void (*)();
using Loader = Proc (*)(const char*);
using DebugProc = void (*)(GLenum, GLenum, GLuint, GLenum, GLsizei, const GLchar*, const void*);

constexpr GLenum FALSE_ = 0;
constexpr GLenum TRUE_ = 1;
constexpr GLenum COLOR_BUFFER_BIT = 0x00004000;
constexpr GLenum BLEND = 0x0BE2;
constexpr GLenum SRC_ALPHA = 0x0302;
constexpr GLenum ONE_MINUS_SRC_ALPHA = 0x0303;
constexpr GLenum DYNAMIC_DRAW = 0x88E8;
constexpr GLenum FLOAT = 0x1406;
constexpr GLenum TRIANGLES = 0x0004;
constexpr GLenum VERTEX_SHADER = 0x8B31;
constexpr GLenum FRAGMENT_SHADER = 0x8B30;
constexpr GLenum COMPILE_STATUS = 0x8B81;
constexpr GLenum LINK_STATUS = 0x8B82;
constexpr GLenum VERSION = 0x1F02;
constexpr GLenum SHADING_LANGUAGE_VERSION = 0x8B8C;
constexpr GLenum DEBUG_OUTPUT = 0x92E0;
constexpr GLenum DEBUG_OUTPUT_SYNCHRONOUS = 0x8242;
constexpr GLenum DEBUG_SEVERITY_NOTIFICATION = 0x826B;
constexpr GLenum DONT_CARE = 0x1100;
constexpr GLenum BUFFER = 0x82E0;
constexpr GLenum VERTEX_ARRAY = 0x8074;
constexpr GLenum PROGRAM = 0x82E2;
constexpr GLenum TEXTURE = 0x1702;
constexpr GLenum TEXTURE_2D = 0x0DE1;
constexpr GLenum R8 = 0x8229;
constexpr GLenum RED = 0x1903;
constexpr GLenum UNSIGNED_BYTE = 0x1401;
constexpr GLenum TEXTURE_MIN_FILTER = 0x2801;
constexpr GLenum TEXTURE_MAG_FILTER = 0x2800;
constexpr GLenum TEXTURE_WRAP_S = 0x2802;
constexpr GLenum TEXTURE_WRAP_T = 0x2803;
constexpr GLenum LINEAR = 0x2601;
constexpr GLenum LINEAR_MIPMAP_LINEAR = 0x2703;
constexpr GLenum CLAMP_TO_EDGE = 0x812F;
constexpr GLenum MULTISAMPLE = 0x809D;

extern void (*Viewport)(GLint, GLint, GLsizei, GLsizei);
extern void (*ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
extern void (*Clear)(GLenum);
extern void (*Enable)(GLenum);
extern void (*BlendFunc)(GLenum, GLenum);
extern const GLubyte* (*GetString)(GLenum);
extern GLuint (*CreateShader)(GLenum);
extern void (*ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
extern void (*CompileShader)(GLuint);
extern void (*GetShaderiv)(GLuint, GLenum, GLint*);
extern void (*GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
extern void (*DeleteShader)(GLuint);
extern GLuint (*CreateProgram)();
extern void (*AttachShader)(GLuint, GLuint);
extern void (*LinkProgram)(GLuint);
extern void (*GetProgramiv)(GLuint, GLenum, GLint*);
extern void (*GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
extern void (*DeleteProgram)(GLuint);
extern void (*UseProgram)(GLuint);
extern void (*CreateVertexArrays)(GLsizei, GLuint*);
extern void (*BindVertexArray)(GLuint);
extern void (*DeleteVertexArrays)(GLsizei, const GLuint*);
extern void (*CreateBuffers)(GLsizei, GLuint*);
extern void (*NamedBufferData)(GLuint, GLsizeiptr, const void*, GLenum);
extern void (*DeleteBuffers)(GLsizei, const GLuint*);
extern void (*VertexArrayVertexBuffer)(GLuint, GLuint, GLuint, GLintptr, GLsizei);
extern void (*EnableVertexArrayAttrib)(GLuint, GLuint);
extern void (*VertexArrayAttribFormat)(GLuint, GLuint, GLint, GLenum, GLboolean, GLuint);
extern void (*VertexArrayAttribBinding)(GLuint, GLuint, GLuint);
extern GLint (*GetUniformLocation)(GLuint, const GLchar*);
extern void (*ProgramUniform2f)(GLuint, GLint, GLfloat, GLfloat);
extern void (*DrawArrays)(GLenum, GLint, GLsizei);
extern void (*DebugMessageCallback)(DebugProc, const void*);
extern void (*DebugMessageControl)(GLenum, GLenum, GLenum, GLsizei, const GLuint*, GLboolean);
extern void (*ObjectLabel)(GLenum, GLuint, GLsizei, const GLchar*);
extern void (*CreateTextures)(GLenum, GLsizei, GLuint*);
extern void (*TextureStorage2D)(GLuint, GLsizei, GLenum, GLsizei, GLsizei);
extern void (*TextureSubImage2D)(GLuint, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*);
extern void (*TextureParameteri)(GLuint, GLenum, GLint);
extern void (*GenerateTextureMipmap)(GLuint);
extern void (*DeleteTextures)(GLsizei, const GLuint*);
extern void (*BindTextureUnit)(GLuint, GLuint);

void load(Loader loader);
void enable_debug_output();
[[nodiscard]] std::string_view version_string();
[[nodiscard]] std::string_view shading_language_version_string();
[[nodiscard]] GLuint compile_program(std::string_view vertex_source, std::string_view fragment_source);

} // namespace dls::gl
