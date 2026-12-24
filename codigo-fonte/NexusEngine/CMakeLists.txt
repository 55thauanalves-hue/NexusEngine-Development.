cmake_minimum_required(VERSION 3.20)
project(NexusEngine VERSION 1.9.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NEXUS_ENABLE_VULKAN "Enable real Vulkan renderer backend (requires Vulkan SDK)" OFF)
option(NEXUS_ENABLE_DESKTOP_GUI "Build SDL2 + Vulkan + Dear ImGui desktop editor app" OFF)
option(NEXUS_ENABLE_MINIAUDIO "Enable miniaudio hardware audio playback backend" OFF)

add_library(nexus_core
    engine/src/logger.cpp
    engine/src/resource_manager.cpp
    engine/src/scene.cpp
    engine/src/character.cpp
    engine/src/physics.cpp
    engine/src/mesh.cpp
    engine/src/gltf_loader.cpp
    engine/src/image_loader.cpp
    engine/src/skeleton_animator.cpp
    engine/src/terrain.cpp
    engine/src/world_builder.cpp
    engine/src/camera.cpp
    engine/src/software_preview.cpp
    engine/src/vulkan_renderer.cpp
    engine/src/local_http.cpp
    engine/src/nexus_ai.cpp
    engine/src/editor_cli.cpp
    engine/src/editor_state.cpp
    engine/src/editor_shell.cpp
    engine/src/viewport_picker.cpp
    engine/src/ai_editor_bridge.cpp
    engine/src/touch_controls.cpp
)
target_include_directories(nexus_core PUBLIC engine/include)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
    target_include_directories(nexus_core PUBLIC third_party)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/tinygltf")
    target_include_directories(nexus_core PUBLIC third_party/tinygltf)
endif()

if(NEXUS_ENABLE_MINIAUDIO)
    target_compile_definitions(nexus_core PUBLIC NEXUS_ENABLE_MINIAUDIO=1)
endif()

if(NEXUS_ENABLE_VULKAN)
    find_package(Vulkan REQUIRED)
    target_compile_definitions(nexus_core PUBLIC NEXUS_ENABLE_VULKAN=1)
    target_link_libraries(nexus_core PUBLIC Vulkan::Vulkan)
endif()

if(MSVC)
    target_compile_options(nexus_core PRIVATE /W4)
else()
    target_compile_options(nexus_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(nexus_demo examples/physics_demo.cpp)
target_link_libraries(nexus_demo PRIVATE nexus_core)

add_executable(nexus_editor_app apps/nexus_editor_app.cpp)
target_link_libraries(nexus_editor_app PRIVATE nexus_core)
if(NEXUS_ENABLE_DESKTOP_GUI)
    find_package(SDL2 REQUIRED)
    find_package(Vulkan REQUIRED)
    target_compile_definitions(nexus_editor_app PRIVATE NEXUS_ENABLE_DESKTOP_GUI=1)
    target_include_directories(nexus_editor_app PRIVATE third_party/imgui third_party/imgui/backends)
    target_sources(nexus_editor_app PRIVATE
        third_party/imgui/imgui.cpp
        third_party/imgui/imgui_draw.cpp
        third_party/imgui/imgui_tables.cpp
        third_party/imgui/imgui_widgets.cpp
        third_party/imgui/backends/imgui_impl_sdl2.cpp
    )
    target_link_libraries(nexus_editor_app PRIVATE SDL2::SDL2 Vulkan::Vulkan)
endif()

enable_testing()
add_executable(nexus_tests tests/nexus_tests.cpp)
target_link_libraries(nexus_tests PRIVATE nexus_core)
add_test(NAME nexus_unit_tests COMMAND nexus_tests)
