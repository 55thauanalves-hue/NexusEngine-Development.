// Android NativeActivity entry point template for NEXUS ENGINE 0.2.
// Requires Android NDK (android_native_app_glue) to compile.
#ifdef __ANDROID__
#include <android/log.h>
#include <android_native_app_glue.h>
#include "nexus/physics/physics.hpp"
#include "nexus/render/camera.hpp"
#include "nexus/render/vulkan_renderer.hpp"
#include "nexus/scene/scene.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "NexusEngine", __VA_ARGS__)

static void handle_cmd(struct android_app* app, int32_t cmd) {
    auto* renderer = static_cast<nexus::VulkanRenderer*>(app->userData);
    if (cmd == APP_CMD_INIT_WINDOW && app->window != nullptr && renderer != nullptr) {
        nexus::VulkanConfig cfg{};
        cfg.appName = "NexusEngineAndroid";
        std::string err;
        if (!renderer->initialize(cfg, app->window, &err)) {
            LOGI("Vulkan init failed: %s", err.c_str());
        } else {
            LOGI("Vulkan initialized on: %s", renderer->deviceName().c_str());
        }
    } else if (cmd == APP_CMD_TERM_WINDOW && renderer != nullptr) {
        renderer->shutdown();
    }
}

void android_main(struct android_app* state) {
    nexus::VulkanRenderer renderer;
    nexus::Scene scene;
    nexus::Camera camera;
    nexus::PhysicsWorld physics;

    state->userData = &renderer;
    state->onAppCmd = handle_cmd;

    while (true) {
        int events = 0;
        struct android_poll_source* source = nullptr;
        while (ALooper_pollAll(0, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source != nullptr) source->process(state, source);
            if (state->destroyRequested != 0) {
                renderer.shutdown();
                return;
            }
        }
        physics.step(scene.entities(), 1.0f / 60.0f);
        if (renderer.isInitialized()) {
            renderer.drawFrame(scene, camera);
        }
    }
}
#endif
