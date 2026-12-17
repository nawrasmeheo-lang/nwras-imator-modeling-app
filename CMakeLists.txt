cmake_minimum_required(VERSION 3.20)
project(NwrasImatorModelingApp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# Keep the native build independent of the Wayland scanner tool.
# X11 is sufficient for the Linux CI runner and remains compatible with
# the lightweight OpenGL 3.3 compatibility-profile viewport target.
if(UNIX AND NOT APPLE)
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glfw)

find_package(OpenGL REQUIRED)

add_executable(nwras-imator
    src/main.cpp
)
target_link_libraries(nwras-imator PRIVATE glfw OpenGL::GL)

if(MSVC)
    target_compile_options(nwras-imator PRIVATE /W4)
else()
    target_compile_options(nwras-imator PRIVATE -Wall -Wextra -Wpedantic)
endif()
