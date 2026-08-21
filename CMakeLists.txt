cmake_minimum_required(VERSION 3.25)
project(dls_cpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DLS_BUILD_APP "Build the GLFW/OpenGL editor" ON)
option(DLS_BUILD_TESTS "Build core tests" ON)
option(DLS_BUILD_RENDER_TESTS "Build headless rendering/layout tests" ON)
option(DLS_FETCH_GLFW "Fetch GLFW if it is not installed" OFF)

add_library(dls_core
    src/core/json.cpp
    src/core/yaml.cpp
    src/core/model.cpp
    src/core/legacy_json.cpp
    src/core/storage.cpp
    src/core/logic.cpp
    src/core/netlist.cpp
    src/core/project.cpp
    src/core/simulator.cpp
    src/core/instruction_memory.cpp
    src/core/execution.cpp
    src/core/multicpu_execution.cpp
)
target_include_directories(dls_core PUBLIC include)

add_library(dls_render
    src/app/font.cpp
    src/app/renderer.cpp
    src/app/software_render_device.cpp
    src/app/editor_layout.cpp
)
target_include_directories(dls_render PUBLIC src/app include)
if(UNIX AND NOT APPLE)
    target_link_libraries(dls_render PRIVATE dl)
endif()

add_executable(dls_cli src/cli.cpp)
target_link_libraries(dls_cli PRIVATE dls_core)

if(DLS_BUILD_APP)
    find_package(glfw3 3.3 QUIET)
    if(NOT TARGET glfw AND NOT TARGET glfw3::glfw AND DLS_FETCH_GLFW)
        include(FetchContent)
        FetchContent_Declare(glfw
            GIT_REPOSITORY https://github.com/glfw/glfw.git
            GIT_TAG 3.4
            GIT_SHALLOW TRUE
        )
        set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(glfw)
    endif()

    if(TARGET glfw)
        set(DLS_GLFW_TARGET glfw)
    elseif(TARGET glfw3::glfw)
        set(DLS_GLFW_TARGET glfw3::glfw)
    else()
        message(FATAL_ERROR "GLFW was not found. Install glfw3, set DLS_FETCH_GLFW=ON, or configure with DLS_BUILD_APP=OFF.")
    endif()
endif()

if(DLS_BUILD_APP)
    add_executable(dls
        src/app/main.cpp
        src/app/gl.cpp
        src/app/open_gl_render_device.cpp
        src/app/editor.cpp
    )
    target_include_directories(dls PRIVATE src/app)
    target_link_libraries(dls PRIVATE dls_core dls_render ${DLS_GLFW_TARGET})
    if(UNIX AND NOT APPLE)
        target_link_libraries(dls PRIVATE dl)
    endif()
endif()

if(DLS_BUILD_TESTS)
    enable_testing()
    add_executable(dls_tests tests/tests.cpp)
    target_link_libraries(dls_tests PRIVATE dls_core)
    target_compile_definitions(dls_tests PRIVATE
        DLS_TEST_PROJECT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples/cpu-evolution"
    )
    add_test(NAME dls_tests COMMAND dls_tests)

    add_executable(dls_gl_tests
        tests/gl_tests.cpp
        src/app/gl.cpp
    )
    target_include_directories(dls_gl_tests PRIVATE src/app)
    add_test(NAME dls_gl_tests COMMAND dls_gl_tests)
endif()

if(DLS_BUILD_RENDER_TESTS)
    enable_testing()
    add_executable(dls_render_tests
        tests/render_tests.cpp
        src/app/editor.cpp
    )
    target_include_directories(dls_render_tests PRIVATE src/app)
    target_compile_definitions(dls_render_tests PRIVATE
        DLS_TEST_PROJECT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/examples/cpu-evolution"
        DLS_HEADLESS_EDITOR=1
    )
    target_link_libraries(dls_render_tests PRIVATE dls_core dls_render)
    if(UNIX AND NOT APPLE)
        target_link_libraries(dls_render_tests PRIVATE dl)
    endif()
    add_test(NAME dls_render_tests
        COMMAND dls_render_tests "${CMAKE_CURRENT_BINARY_DIR}/render-artifacts")
endif()
