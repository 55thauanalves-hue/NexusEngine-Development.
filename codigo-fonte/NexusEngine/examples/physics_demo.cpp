#include "nexus/ai/ai_editor_bridge.hpp"
#include "nexus/animation/skeleton_animator.hpp"
#include "nexus/audio/audio_engine.hpp"
#include "nexus/audio/wav_writer.hpp"
#include "nexus/editor/editor_shell.hpp"
#include "nexus/editor/editor_state.hpp"
#include "nexus/physics/physics.hpp"
#include "nexus/render/camera.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/mesh.hpp"
#include "nexus/render/software_preview.hpp"
#include "nexus/render/terrain.hpp"
#include "nexus/render/vulkan_renderer.hpp"
#include "nexus/render/world_builder.hpp"
#include "nexus/scene/scene.hpp"
#include <iostream>

int main() {
    std::cout << "=== NEXUS ENGINE 1.7 - Real Ambient WAVs + Editor Readiness + Santa Bruma ===\n";
    std::cout << "Vulkan backend compiled: "
              << (nexus::VulkanRenderer::isBackendCompiled() ? "yes" : "no (headless software preview)") << "\n";

    nexus::Scene scene;
    nexus::Terrain terrain(37, 40.0f, 2.5f, 2026);
    nexus::WorldBuilder::scatterRocks(scene, terrain, 7, 4.2f, 4049);
    nexus::WorldBuilder::scatterVegetation(scene, terrain, 16, 2.8f, 7711);

    nexus::PhysicsWorld physics;
    physics.setTerrain(&terrain);
    nexus::RenderSettings settings;
    settings.applyPreset(nexus::QualityPreset::High);

    nexus::Camera cam;
    cam.followDistance = 7.2f;
    cam.yawRadians = -1.25f;
    cam.pitchRadians = -0.18f;
    cam.position = {1.8f, 2.8f, 6.2f};
    cam.lookAt({0.8f, 1.1f, -1.8f});

    nexus::EditorState editor(scene, cam);
    nexus::NexusAI ai;
    ai.grant(nexus::AIPermission::EditCode);
    ai.grant(nexus::AIPermission::CreateFiles);
    nexus::AIEditorBridge bridge(ai, editor, scene, &terrain, &settings);
    nexus::EditorShell shell(scene, physics, cam, editor, bridge, &terrain, &settings);

    shell.sendAIChat("Crie uma casa abandonada.");
    shell.sendAIChat("Coloque árvores ao redor do terreno.");
    shell.sendAIChat("Adicione uma iluminação noturna.");
    shell.sendAIChat("Crie um personagem jogável.");
    shell.sendAIChat("Adicione colisão nas pedras.");
    nexus::WorldBuilder::scatterTrees(scene, terrain, 6, 7.5f, 9915);

    // Add glowing porch lantern marker for DARK FOREST / Santa Bruma
    const float lanternX = 2.0f;
    const float lanternZ = -0.6f;
    const float lanternY = terrain.sampleHeight(lanternX, lanternZ) + 1.15f;
    auto& lantern = scene.createEntity("PorchLantern_SantaBruma");
    lantern.tag = "lantern";
    lantern.meshName = "sphere";
    lantern.isStatic = true;
    lantern.isTrigger = true;
    lantern.sphereRadius = 0.16f;
    lantern.transform.position = {lanternX, lanternY, lanternZ};
    lantern.material.albedo = {1.0f, 0.78f, 0.36f};
    lantern.material.emissive = {1.2f, 0.75f, 0.25f};
    settings.pointLights.push_back({lantern.transform.position, {1.0f, 0.72f, 0.32f}, 11.0f, 16.0f});

    const bool savedSanta = editor.saveScene("assets/scenes/santa_bruma.nxscene");
    std::cout << "Saved santa_bruma.nxscene (ok=" << savedSanta << ", entities=" << scene.count() << ")\n";

    // Exercise smooth animation crossfade Idle -> Run
    nexus::SkeletonAnimator animator;
    animator.crossfadeTo("Run", 0.20f, true);
    animator.advance(0.10f);
    const auto pose = animator.currentPose();
    const float leftLegX = pose.count("leftLeg") ? pose.at("leftLeg").rotationEuler.x : 0.0f;
    std::cout << "Animation crossfade Idle->Run: weight=" << animator.blendWeight()
              << " leftLeg.rotX=" << leftLegX << " rad\n";

    // Generate real playable 16-bit PCM ambient WAV files for DARK FOREST: Santa Bruma
    const bool wOk = nexus::WavWriter::generateWindWav("assets/audio/wind_forest.wav", 2.0f);
    const bool cOk = nexus::WavWriter::generateCricketsWav("assets/audio/crickets_night.wav", 2.0f);
    nexus::AudioEngine audio;
    audio.queueClip("assets/audio/wind_forest.wav", 0.65f, true);
    audio.queueClip("assets/audio/crickets_night.wav", 0.45f, true);
    std::cout << "Ambient WAVs generated: wind=" << wOk << " crickets=" << cOk
              << " | miniaudio compiled=" << (nexus::AudioEngine::isMiniaudioCompiled() ? "yes" : "no")
              << " | queued=" << audio.pendingCount() << "\n";

    shell.orbitViewportCamera(0.24f, -0.04f);
    shell.zoomViewportCamera(-0.8f);

    if (shell.renderViewportPPM("nexus_17_preview.ppm", 800, 450)) {
        std::cout << "Viewport 3D (software rasterizer) salvo em: nexus_17_preview.ppm\n";
    }
    return savedSanta ? 0 : 1;
}
