// NEXUS ENGINE 1.3 - Desktop GUI Editor Entry Point (SDL2 + Vulkan + Dear ImGui)
//
// NOTE: This target is gated behind CMake option -DNEXUS_ENABLE_DESKTOP_GUI=ON.
// It is NOT compiled in headless environments without SDL2, Vulkan SDK, and Dear ImGui.
// See docs/SETUP_DESKTOP_GUI.md for free installation steps.

#include "nexus/ai/ai_editor_bridge.hpp"
#include "nexus/editor/editor_shell.hpp"
#include "nexus/editor/editor_state.hpp"
#include "nexus/physics/physics.hpp"
#include "nexus/render/camera.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/terrain.hpp"
#include "nexus/render/vulkan_renderer.hpp"
#include "nexus/render/world_builder.hpp"
#include "nexus/scene/scene.hpp"

#include <iostream>
#include <vector>

#ifdef NEXUS_ENABLE_DESKTOP_GUI
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include "imgui.h"
#include "backends/imgui_impl_sdl2.h"
#endif

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

#ifndef NEXUS_ENABLE_DESKTOP_GUI
    std::cout << "NEXUS Editor Desktop GUI was built without NEXUS_ENABLE_DESKTOP_GUI=ON.\n"
              << "Install SDL2, Vulkan SDK, glslangValidator, and Dear ImGui (all free/open-source).\n"
              << "See docs/SETUP_DESKTOP_GUI.md for exact instructions.\n";
    return 0;
#else
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "NEXUS ENGINE 1.9 Editor - Santa Bruma (DARK FOREST)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1280, 720,
        SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    nexus::Scene scene;
    nexus::Terrain terrain(37, 40.0f, 2.5f, 2026);
    if (!scene.loadFromFile("assets/scenes/santa_bruma.nxscene")) {
        nexus::WorldBuilder::scatterTrees(scene, terrain, 10, 5.5f, 8081);
        nexus::WorldBuilder::scatterRocks(scene, terrain, 6, 4.5f, 4049);
        nexus::WorldBuilder::placeHouse(scene, terrain, "AbandonedHouse_SantaBruma", -3.2f, -3.5f);
    }

    nexus::PhysicsWorld physics;
    physics.setTerrain(&terrain);
    nexus::RenderSettings settings;
    settings.applyPreset(nexus::QualityPreset::High);

    nexus::Camera cam;
    cam.position = {0.0f, 4.0f, 10.0f};
    cam.lookAt({0.0f, 1.0f, 0.0f});

    nexus::EditorState editorState(scene, cam);
    nexus::NexusAI ai;
    ai.grant(nexus::AIPermission::EditCode);
    ai.grant(nexus::AIPermission::CreateFiles);
    nexus::AIEditorBridge aiBridge(ai, editorState, scene, &terrain, &settings);
    nexus::EditorShell shell(scene, physics, cam, editorState, aiBridge, &terrain, &settings);
    shell.refreshAssetBrowser("assets");

    nexus::VulkanRenderer renderer;
    nexus::VulkanConfig vkCfg{};
    vkCfg.width = 1280;
    vkCfg.height = 720;
    vkCfg.vertShaderSpv = "build/shaders/pbr_basic.vert.spv";
    vkCfg.fragShaderSpv = "build/shaders/pbr_basic.frag.spv";
    unsigned int sdlExtCount = 0;
    SDL_Vulkan_GetInstanceExtensions(window, &sdlExtCount, nullptr);
    std::vector<const char*> sdlExts(sdlExtCount);
    if (sdlExtCount > 0 && SDL_Vulkan_GetInstanceExtensions(window, &sdlExtCount, sdlExts.data())) {
        for (const char* ext : sdlExts) vkCfg.requiredInstanceExtensions.emplace_back(ext);
    }
    vkCfg.createSurfaceFn = [window](void* inst, void* outSurf) {
        return SDL_Vulkan_CreateSurface(
                   window,
                   reinterpret_cast<VkInstance>(inst),
                   reinterpret_cast<VkSurfaceKHR*>(outSurf)) == SDL_TRUE;
    };
    std::string vkErr;
    if (!renderer.initialize(vkCfg, nullptr, &vkErr)) {
        std::cerr << "VulkanRenderer init failed: " << vkErr << "\n";
    } else {
        renderer.uploadMesh("terrain", terrain.buildMesh());
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForVulkan(window);

    bool running = true;
    bool rightDragging = false;
    char aiPrompt[256] = "";
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_RESIZED) {
                renderer.resize(static_cast<std::uint32_t>(ev.window.data1),
                                static_cast<std::uint32_t>(ev.window.data2));
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_RIGHT &&
                !ImGui::GetIO().WantCaptureMouse) {
                rightDragging = true;
            }
            if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_RIGHT) {
                rightDragging = false;
            }
            if (ev.type == SDL_MOUSEMOTION && rightDragging) {
                shell.orbitViewportCamera(static_cast<float>(ev.motion.xrel) * 0.008f,
                                          static_cast<float>(-ev.motion.yrel) * 0.008f);
            }
            if (ev.type == SDL_MOUSEWHEEL && !ImGui::GetIO().WantCaptureMouse) {
                shell.zoomViewportCamera(static_cast<float>(-ev.wheel.y) * 0.75f);
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT &&
                !ImGui::GetIO().WantCaptureMouse) {
                int w = 0, h = 0;
                SDL_GetWindowSize(window, &w, &h);
                shell.selectAtViewportPixel(static_cast<float>(ev.button.x),
                                            static_cast<float>(ev.button.y), w, h);
            }
        }

        shell.tick(1.0f / 60.0f);

        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // Top toolbar: Play / Pause / Stop
        ImGui::Begin("Toolbar");
        if (ImGui::Button("Play"))  shell.play();
        ImGui::SameLine();
        if (ImGui::Button("Pause")) shell.pause();
        ImGui::SameLine();
        if (ImGui::Button("Stop"))  shell.stop();
        ImGui::SameLine();
        ImGui::Text("Mode: %s", shell.simulationModeName().c_str());
        ImGui::SameLine();
        if (ImGui::Button("Load Santa Bruma")) scene.loadFromFile("assets/scenes/santa_bruma.nxscene");
        ImGui::SameLine();
        if (ImGui::Button("Reset Camera")) { cam.position = {1.8f, 2.8f, 6.2f}; cam.lookAt({0.8f, 1.1f, -1.8f}); }
        ImGui::End();

        // Hierarchy panel
        ImGui::Begin("Hierarchy");
        for (const auto& entry : editorState.listHierarchy()) {
            if (ImGui::Selectable(entry.name.c_str(), entry.selected)) {
                editorState.selectEntity(entry.id);
            }
        }
        ImGui::End();

        // Inspector panel
        ImGui::Begin("Inspector");
        if (auto* sel = editorState.selectedEntity()) {
            ImGui::Text("Selected: %s", sel->name.c_str());
            ImGui::DragFloat3("Position", &sel->transform.position.x, 0.1f);
            ImGui::DragFloat3("Rotation", &sel->transform.rotation.x, 0.05f);
            ImGui::DragFloat3("Scale", &sel->transform.scale.x, 0.05f);
            ImGui::Text("Tag: %s | Mesh: %s", sel->tag.c_str(), sel->meshName.c_str());
            ImGui::ColorEdit3("Albedo", &sel->material.albedo.x);
        } else {
            ImGui::TextUnformatted("No object selected.");
        }
        ImGui::End();

        // Asset Browser
        ImGui::Begin("Assets");
        if (ImGui::Button("Refresh")) shell.refreshAssetBrowser("assets");
        for (const auto& a : shell.assetList()) {
            ImGui::Text("[%s] %s (%llu B)", a.category.c_str(), a.path.c_str(),
                        static_cast<unsigned long long>(a.sizeBytes));
        }
        ImGui::End();

        // Console
        ImGui::Begin("Console");
        for (const auto& c : shell.consoleLog()) {
            ImGui::Text("[%s] %s", c.level.c_str(), c.message.c_str());
        }
        ImGui::End();

        // NEXUS AI Chat Panel (local offline rules)
        ImGui::Begin("NEXUS AI (Local)");
        for (const auto& m : shell.chatHistory()) {
            ImGui::TextWrapped("%s: %s", m.sender.c_str(), m.text.c_str());
        }
        if (ImGui::InputText("Prompt", aiPrompt, sizeof(aiPrompt), ImGuiInputTextFlags_EnterReturnsTrue)) {
            shell.sendAIChat(aiPrompt);
            aiPrompt[0] = '\0';
        }
        if (ImGui::Button("Undo AI")) shell.undoFromAI();
        ImGui::End();

        ImGui::Render();
        if (renderer.isInitialized()) {
            renderer.drawFrame(scene, cam, &vkErr);
        }
    }

    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
#endif
}
