#include "gl.hpp"

#include <cassert>
#include <stdexcept>
#include <vector>

namespace {

using namespace dls::gl;

struct StubState {
    GLuint next_shader{1};
    GLuint next_program{10};
    GLuint failed_shader{};
    bool fail_link{};
    std::vector<GLuint> deleted_shaders;
    std::vector<GLuint> deleted_programs;
} state;

GLuint create_shader(GLenum) { return state.next_shader++; }
void shader_source(GLuint, GLsizei, const GLchar* const*, const GLint*) {}
void compile_shader(GLuint) {}
void get_shader_status(GLuint shader, GLenum, GLint* status) {
    *status = shader == state.failed_shader ? 0 : 1;
}
void get_shader_log(GLuint, GLsizei, GLsizei* used, GLchar*) { *used = 0; }
void delete_shader(GLuint shader) { state.deleted_shaders.push_back(shader); }

GLuint create_program() { return state.next_program++; }
void attach_shader(GLuint, GLuint) {}
void link_program(GLuint) {}
void get_program_status(GLuint, GLenum, GLint* status) { *status = state.fail_link ? 0 : 1; }
void get_program_log(GLuint, GLsizei, GLsizei* used, GLchar*) { *used = 0; }
void delete_program(GLuint program) { state.deleted_programs.push_back(program); }

void install_stubs() {
    CreateShader = create_shader;
    ShaderSource = shader_source;
    CompileShader = compile_shader;
    GetShaderiv = get_shader_status;
    GetShaderInfoLog = get_shader_log;
    DeleteShader = delete_shader;
    CreateProgram = create_program;
    AttachShader = attach_shader;
    LinkProgram = link_program;
    GetProgramiv = get_program_status;
    GetProgramInfoLog = get_program_log;
    DeleteProgram = delete_program;
}

void reset() {
    state = {};
    install_stubs();
}

void expect_compile_failure() {
    reset();
    state.failed_shader = 2;
    try {
        (void)compile_program("vertex", "fragment");
        assert(false);
    } catch (const std::runtime_error&) {
    }
    assert((state.deleted_shaders == std::vector<GLuint>{2, 1}));
    assert(state.deleted_programs.empty());
}

void expect_link_failure() {
    reset();
    state.fail_link = true;
    try {
        (void)compile_program("vertex", "fragment");
        assert(false);
    } catch (const std::runtime_error&) {
    }
    assert((state.deleted_shaders == std::vector<GLuint>{2, 1}));
    assert((state.deleted_programs == std::vector<GLuint>{10}));
}

void expect_successful_transfer() {
    reset();
    const GLuint program = compile_program("vertex", "fragment");
    assert(program == 10);
    assert((state.deleted_shaders == std::vector<GLuint>{2, 1}));
    assert(state.deleted_programs.empty());
    DeleteProgram(program);
}

} // namespace

int main() {
    expect_compile_failure();
    expect_link_failure();
    expect_successful_transfer();
}
