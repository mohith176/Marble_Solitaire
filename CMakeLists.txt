cmake_minimum_required(VERSION 3.10.0)
project(Assgn_1 VERSION 0.1.0 LANGUAGES C CXX)
cmake_policy(SET CMP0072 NEW)

find_package(OpenGL REQUIRED)

# ImGui source files
set(IMGUI_SOURCES
    imgui/imgui.cpp
    imgui/imgui_draw.cpp
    imgui/imgui_tables.cpp
    imgui/imgui_widgets.cpp
    imgui/imgui_demo.cpp
)

# ImGui backend sources
set(IMGUI_BACKEND_SOURCES
    imgui/backends/imgui_impl_glfw.cpp
    imgui/backends/imgui_impl_opengl3.cpp
)

add_executable(Assgn_1 
    main.cpp
    glad/glad.h
    glad/glad.c
    ${IMGUI_SOURCES}
    ${IMGUI_BACKEND_SOURCES}
)

# Include ImGui directories
target_include_directories(Assgn_1 PRIVATE 
    imgui
    imgui/backends
)

target_link_libraries(Assgn_1 
    glfw
    OpenGL::GL
)

include(CTest)
enable_testing()

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)