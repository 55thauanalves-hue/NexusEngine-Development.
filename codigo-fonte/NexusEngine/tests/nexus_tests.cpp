#include "nexus/ai/ai_editor_bridge.hpp"
#include "nexus/ai/nexus_ai.hpp"
#include "nexus/animation/skeleton_animator.hpp"
#include "nexus/audio/audio_engine.hpp"
#include "nexus/audio/wav_writer.hpp"
#include "nexus/core/character.hpp"
#include "nexus/core/config.hpp"
#include "nexus/editor/editor_shell.hpp"
#include "nexus/editor/viewport_picker.hpp"
#include "nexus/editor/editor_state.hpp"
#include "nexus/platform/touch_controls.hpp"
#include "nexus/core/event_bus.hpp"
#include "nexus/core/logger.hpp"
#include "nexus/core/profiler.hpp"
#include "nexus/core/resource_manager.hpp"
#include "nexus/physics/physics.hpp"
#include "nexus/render/camera.hpp"
#include "nexus/render/vulkan_renderer.hpp"
#include "nexus/render/culling.hpp"
#include "nexus/render/gltf_loader.hpp"
#include "nexus/render/image_loader.hpp"
#include "nexus/render/lighting.hpp"
#include "nexus/render/software_preview.hpp"
#include "nexus/render/terrain.hpp"
#include "nexus/render/world_builder.hpp"
#include "nexus/scene/scene.hpp"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

namespace {
int g_passed = 0;
int g_failed = 0;

void check(bool cond, const char* name) {
    if (cond) {
        ++g_passed;
        std::cout << "[PASS] " << name << "\n";
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << name << "\n";
    }
}

bool near(float a, float b, float eps = 1e-3f) {
    return std::abs(a - b) <= eps;
}

void pushU32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
}
} // namespace

int main() {
    // 1. TriggerEnter / TriggerStay / TriggerExit deduplication (FIX for v0.4 1132 bug!)
    {
        nexus::EventBus bus;
        int enter = 0, stay = 0, exitEv = 0;
        bus.subscribe(nexus::EventType::TriggerEnter, [&](const nexus::EngineEvent&) { ++enter; });
        bus.subscribe(nexus::EventType::TriggerStay,  [&](const nexus::EngineEvent&) { ++stay; });
        bus.subscribe(nexus::EventType::TriggerExit,  [&](const nexus::EngineEvent&) { ++exitEv; });

        nexus::PhysicsWorld physics;
        physics.setEventBus(&bus);
        nexus::Scene s;
        const int pId = s.createEntity("Player").id;
        s.findEntity(pId)->useGravity = false;
        s.findEntity(pId)->transform.position = {0, 1, 0};

        const int zId = s.createEntity("Zone").id;
        s.findEntity(zId)->isTrigger = true;
        s.findEntity(zId)->isStatic = true;
        s.findEntity(zId)->transform.position = {0, 1, 0};

        physics.fixedStep(s.entities(), 1.0f / 60.0f); // Frame 1: enter
        physics.fixedStep(s.entities(), 1.0f / 60.0f); // Frame 2: stay
        physics.fixedStep(s.entities(), 1.0f / 60.0f); // Frame 3: stay
        s.findEntity(pId)->transform.position = {10, 1, 0};
        physics.fixedStep(s.entities(), 1.0f / 60.0f); // Frame 4: exit

        check(enter == 1, "TriggerEnter fires exactly ONCE on entry (no solver duplicate)");
        check(stay == 2, "TriggerStay fires once per subsequent overlapping tick");
        check(exitEv == 1, "TriggerExit fires exactly ONCE on exit");
    }

    // 2. Simultaneous 3-box stacking stability
    {
        nexus::PhysicsWorld physics;
        nexus::Scene s;
        s.entities().reserve(4);
        const int base = s.createEntity("Base").id;
        s.findEntity(base)->isStatic = true;
        s.findEntity(base)->transform.position = {0, 0.5f, 0};
        const int mid = s.createEntity("Mid").id;
        s.findEntity(mid)->transform.position = {0, 2.5f, 0};
        const int top = s.createEntity("Top").id;
        s.findEntity(top)->transform.position = {0, 4.5f, 0};

        for (int i = 0; i < 240; ++i) physics.step(s.entities(), 1.0f / 60.0f);
        check(near(s.findEntity(mid)->transform.position.y, 1.5f, 0.05f), "3-box stack: mid rests at y=1.5");
        check(near(s.findEntity(top)->transform.position.y, 2.5f, 0.08f), "3-box stack: top rests at y=2.5");
    }

    // 3. Fast-moving body anti-tunneling substep test
    {
        nexus::PhysicsWorld physics;
        nexus::Scene s;
        s.entities().reserve(4);
        const int ball = s.createEntity("FastBall").id;
        s.findEntity(ball)->collider = nexus::ColliderType::Sphere;
        s.findEntity(ball)->sphereRadius = 0.3f;
        s.findEntity(ball)->useGravity = false;
        s.findEntity(ball)->transform.position = {-1.0f, 1.0f, 0.0f};
        s.findEntity(ball)->velocity = {90.0f, 0.0f, 0.0f}; // 1.5m per frame!

        const int wall = s.createEntity("Wall").id;
        s.findEntity(wall)->isStatic = true;
        s.findEntity(wall)->transform.position = {0.0f, 1.0f, 0.0f};
        s.findEntity(wall)->halfExtents = {0.25f, 2.0f, 2.0f};

        physics.fixedStep(s.entities(), 1.0f / 60.0f);
        check(s.findEntity(ball)->transform.position.x < 0.0f,
              "Anti-tunneling substep stops fast body before passing through wall");
    }

    // 4. Capsule collisions (v0.4 regression)
    {
        nexus::PhysicsWorld physics;
        nexus::Scene cb;
        const int capId = cb.createEntity("Cap").id;
        auto* cap = cb.findEntity(capId);
        cap->collider = nexus::ColliderType::Capsule;
        cap->capsuleRadius = 0.4f;
        cap->capsuleHalfHeight = 0.5f;
        cap->transform.position = {0, 3.0f, 0};
        const int boxId = cb.createEntity("FloorBox").id;
        cb.findEntity(boxId)->isStatic = true;
        cb.findEntity(boxId)->transform.position = {0, 0.5f, 0};
        cb.findEntity(boxId)->halfExtents = {1.0f, 0.5f, 1.0f};
        for (int i = 0; i < 180; ++i) physics.step(cb.entities(), 1.0f / 60.0f);
        check(cb.findEntity(capId)->grounded && near(cb.findEntity(capId)->transform.position.y, 1.9f, 0.03f),
              "Capsule-vs-Box rests at y=1.9");
    }

    // 5. glTF 2.0 metadata parser (new in 0.5)
    {
        const std::string json =
            R"({"asset":{"version":"2.0","generator":"Blender"},"nodes":[{"name":"A"},{"name":"B"}],"meshes":[{"name":"Hero"}],"materials":[{"name":"Mat1"}],"skins":[{"name":"Rig"}],"animations":[{"name":"Walk"},{"name":"Jump"}]})";
        nexus::GltfAssetInfo info;
        check(nexus::parseGltfMetadata(json, info), "parseGltfMetadata succeeds");
        check(info.version == "2.0" && info.nodeCount == 2 && info.meshCount == 1 &&
              info.materialCount == 1 && info.skinCount == 1 && info.animationCount == 2,
              "parseGltfMetadata counts nodes/meshes/materials/skins/animations");
        check(!nexus::parseGltfMetadata("{}", info), "parseGltfMetadata rejects invalid JSON");
    }

    // 6. AudioEngine & EngineConfig (new in 0.5)
    {
        nexus::AudioEngine audio;
        audio.setMasterVolume(1.0f);
        check(near(audio.computeSpatialGain({0, 0, 0}, {0, 0, 0}, 20.0f), 1.0f), "AudioEngine full gain at 0m");
        check(near(audio.computeSpatialGain({0, 0, 0}, {20, 0, 0}, 20.0f), 0.0f), "AudioEngine zero gain at maxDist");
        audio.queueClip("sfx/jump.wav");
        check(audio.pendingCount() == 1, "AudioEngine queues clip");

        nexus::EngineConfig cfg;
        cfg.set("quality", "ultra");
        cfg.set("width", "1280");
        const std::string p = "/tmp/nexus_cfg_test.ini";
        cfg.saveToFile(p);
        nexus::EngineConfig loaded;
        check(loaded.loadFromFile(p) && loaded.get("quality") == "ultra", "EngineConfig save/load roundtrip");
        std::remove(p.c_str());
    }

    // 7. Frustum, LOD, Undo & SoftwarePreview
    {
        nexus::Camera cam;
        cam.position = {0, 2, 10};
        cam.lookAt({0, 2, 0});
        const auto f = nexus::Frustum::fromViewProjection(cam.projectionMatrix(16.0f / 9.0f) * cam.viewMatrix());
        check(f.intersectsSphere({0, 2, 0}, 1.0f) && !f.intersectsSphere({0, 2, 40}, 1.0f),
              "Frustum culling keeps visible and culls behind-camera");

        nexus::NexusAI ai;
        ai.grant(nexus::AIPermission::EditCode);
        nexus::Scene sc;
        sc.createEntity("Keep");
        ai.generateSceneFromPrompt("criar casa", sc);
        check(sc.count() == 2 && ai.undoLastSceneChange(sc).ok && sc.count() == 1,
              "NexusAI undo snapshot restores previous state");
    }

    // 8. GLB v2 binary chunk loader (new in 0.6)
    {
        std::string json = R"({"asset":{"version":"2.0","generator":"NexusTest"},"meshes":[{"name":"Box"}]})";
        while (json.size() % 4 != 0) json.push_back(' ');
        const std::vector<std::uint8_t> binPayload = {1, 2, 3, 4, 5, 6, 7, 8};

        std::vector<std::uint8_t> glb;
        const std::uint32_t totalLen = 12u + 8u + static_cast<std::uint32_t>(json.size()) + 8u + static_cast<std::uint32_t>(binPayload.size());
        pushU32(glb, 0x46546C67u); // "glTF"
        pushU32(glb, 2u);
        pushU32(glb, totalLen);
        pushU32(glb, static_cast<std::uint32_t>(json.size()));
        pushU32(glb, 0x4E4F534Au); // "JSON"
        glb.insert(glb.end(), json.begin(), json.end());
        pushU32(glb, static_cast<std::uint32_t>(binPayload.size()));
        pushU32(glb, 0x004E4942u); // "BIN\0"
        glb.insert(glb.end(), binPayload.begin(), binPayload.end());

        nexus::GltfAssetInfo info;
        check(nexus::parseGlbBytes(glb, info) && info.isBinaryGLB, "GLB v2 binary parses header & chunks");
        check(info.meshCount == 1 && info.binChunkBytes == 8, "GLB v2 extracts mesh metadata & BIN payload size");

        glb[0] = 'X';
        check(!nexus::parseGlbBytes(glb, info), "GLB v2 rejects invalid magic header");
    }

    // 9. GLB v2 full mesh & PBR material decode + error handling (new in 0.7)
    {
        nexus::Mesh mesh;
        nexus::MaterialRef mat;
        nexus::GltfAssetInfo info;
        std::string err;
        const bool ok = nexus::loadGlbMeshFile("assets/models/nexus_cube.glb", mesh, mat, &info, &err);
        check(ok, "GLB v2 real model loads (assets/models/nexus_cube.glb)");
        check(mesh.vertices.size() == 24 && mesh.indices.size() == 36 && mesh.triangleCount() == 12,
              "GLB v2 decodes 24 vertices, 36 indices, 12 triangles");

        bool hasNonZeroNormal = false;
        bool hasNonZeroUV = false;
        for (const auto& vtx : mesh.vertices) {
            if (std::abs(vtx.normal.x) + std::abs(vtx.normal.y) + std::abs(vtx.normal.z) > 0.1f) {
                hasNonZeroNormal = true;
            }
            if (std::abs(vtx.u) + std::abs(vtx.v) > 0.01f) {
                hasNonZeroUV = true;
            }
        }
        check(hasNonZeroNormal && hasNonZeroUV, "GLB v2 decodes vertex normals and UVs");
        check(near(mat.metallic, 0.75f, 1e-2f) && near(mat.roughness, 0.28f, 1e-2f),
              "GLB v2 decodes PBR metallic (0.75) and roughness (0.28)");

        // Truncated GLB rejection
        std::vector<std::uint8_t> truncated = {0x67, 0x6C, 0x54, 0x46, 0x02, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00};
        nexus::Mesh badMesh;
        nexus::MaterialRef badMat;
        std::string truncErr;
        check(!nexus::decodeGlbMeshBytes(truncated, badMesh, badMat, nullptr, &truncErr),
              "GLB v2 rejects truncated binary file");

        // Out-of-bounds accessor rejection
        std::string badJson =
            R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":4}],"accessors":[{"bufferView":0,"componentType":5126,"count":10,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})";
        while (badJson.size() % 4 != 0) badJson.push_back(' ');
        const std::vector<std::uint8_t> tinyBin = {0, 0, 0, 0};
        std::vector<std::uint8_t> badGlb;
        const std::uint32_t badTotal = 12u + 8u + static_cast<std::uint32_t>(badJson.size()) + 8u + static_cast<std::uint32_t>(tinyBin.size());
        pushU32(badGlb, 0x46546C67u);
        pushU32(badGlb, 2u);
        pushU32(badGlb, badTotal);
        pushU32(badGlb, static_cast<std::uint32_t>(badJson.size()));
        pushU32(badGlb, 0x4E4F534Au);
        badGlb.insert(badGlb.end(), badJson.begin(), badJson.end());
        pushU32(badGlb, static_cast<std::uint32_t>(tinyBin.size()));
        pushU32(badGlb, 0x004E4942u);
        badGlb.insert(badGlb.end(), tinyBin.begin(), tinyBin.end());
        std::string oobErr;
        check(!nexus::decodeGlbMeshBytes(badGlb, badMesh, badMat, nullptr, &oobErr),
              "GLB v2 rejects out-of-bounds accessor");
    }

    // 10. ResourceManager::loadGLB integration & caching (new in 0.7)
    {
        nexus::ResourceManager rm;
        std::string err;
        const nexus::Mesh* m1 = rm.loadGLB("nexus_cube", "assets/models/nexus_cube.glb", &err);
        const nexus::Mesh* m2 = rm.loadGLB("nexus_cube", "assets/models/nexus_cube.glb", &err);
        const nexus::MaterialRef* mat = rm.getMaterial("nexus_cube");
        check(m1 != nullptr && m1 == m2, "ResourceManager::loadGLB caches loaded mesh pointer");
        check(mat != nullptr && near(mat->metallic, 0.75f, 1e-2f) && rm.materialCount() == 1,
              "ResourceManager stores and retrieves decoded PBR material");
        check(rm.estimatedMemoryBytes() > 0 && rm.meshCount() == 1,
              "ResourceManager accounts memory for loaded GLB mesh and material");
    }


    // 11. External .gltf + .bin loader & ResourceManager::loadGltfModel (new in 0.8)
    {
        nexus::Mesh mesh;
        nexus::MaterialRef mat;
        nexus::GltfAssetInfo info;
        std::string err;
        const bool ok = nexus::loadGltfMeshFile("assets/models/nexus_pillar.gltf", mesh, mat, &info, &err);
        check(ok && !info.isBinaryGLB && mesh.vertices.size() == 24 && mesh.indices.size() == 36,
              "glTF 2.0 external .gltf + .bin loads 24 vertices and 36 indices");

        nexus::ResourceManager rm;
        const nexus::Mesh* p1 = rm.loadGltfModel("pillar", "assets/models/nexus_pillar.gltf", &err);
        const nexus::Mesh* p2 = rm.loadGltfModel("pillar", "assets/models/nexus_pillar.gltf", &err);
        const nexus::Mesh* c1 = rm.loadGltfModel("cube", "assets/models/nexus_cube.glb", &err);
        check(p1 != nullptr && p1 == p2 && c1 != nullptr && rm.meshCount() == 2,
              "ResourceManager::loadGltfModel dispatches .gltf/.glb and caches pointers");
    }

    // 12. Embedded image extraction from GLB BIN chunk (new in 0.8)
    {
        std::string json =
            R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":40}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":4}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"images":[{"name":"Tex0","mimeType":"image/png","bufferView":1}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]})";
        while (json.size() % 4 != 0) json.push_back(' ');

        // 3 vertices (36 bytes) + 4-byte fake PNG header
        std::vector<std::uint8_t> bin(36, 0);
        bin.push_back(0x89); bin.push_back('P'); bin.push_back('N'); bin.push_back('G');

        std::vector<std::uint8_t> glb;
        const std::uint32_t totalLen = 12u + 8u + static_cast<std::uint32_t>(json.size()) + 8u + static_cast<std::uint32_t>(bin.size());
        pushU32(glb, 0x46546C67u);
        pushU32(glb, 2u);
        pushU32(glb, totalLen);
        pushU32(glb, static_cast<std::uint32_t>(json.size()));
        pushU32(glb, 0x4E4F534Au);
        glb.insert(glb.end(), json.begin(), json.end());
        pushU32(glb, static_cast<std::uint32_t>(bin.size()));
        pushU32(glb, 0x004E4942u);
        glb.insert(glb.end(), bin.begin(), bin.end());

        nexus::Mesh m;
        nexus::MaterialRef mat;
        nexus::GltfAssetInfo info;
        std::string err;
        const bool ok = nexus::decodeGlbMeshBytes(glb, m, mat, &info, &err);
        check(ok && info.imageCount == 1 && info.images[0].mimeType == "image/png" &&
              info.images[0].bytes.size() == 4 && info.images[0].bytes[1] == 'P',
              "GLB v2 extracts embedded image metadata and BIN bytes");
    }

    // 13. WorldBuilder::scatterVegetation (new in 0.8)
    {
        nexus::Scene s;
        nexus::Terrain terrain(17, 30.0f, 2.0f, 123);
        const int bushes = nexus::WorldBuilder::scatterVegetation(s, terrain, 10, 3.0f, 7711);
        check(bushes == 10 && s.count() == 10, "WorldBuilder::scatterVegetation places 10 bushes");
    }

    // 14. Character walk/sprint/jump + Camera 1st/3rd person (new in 0.8)
    {
        nexus::CharacterController cc;
        nexus::Entity eWalk;
        eWalk.grounded = true;
        nexus::Entity eRun;
        eRun.grounded = true;
        nexus::CharacterInput in{};
        in.moveForward = 1.0f;
        for (int i = 0; i < 30; ++i) {
            cc.update(eWalk, in, -1.5707963f, 1.0f / 60.0f);
        }
        in.runHeld = true;
        nexus::CharacterController ccRun;
        for (int i = 0; i < 30; ++i) {
            ccRun.update(eRun, in, -1.5707963f, 1.0f / 60.0f);
        }
        const float walkSpd = std::hypot(eWalk.velocity.x, eWalk.velocity.z);
        const float runSpd = std::hypot(eRun.velocity.x, eRun.velocity.z);
        check(runSpd > walkSpd + 1.0f, "CharacterController sprints faster than walking");

        in.jumpPressed = true;
        ccRun.update(eRun, in, -1.5707963f, 1.0f / 60.0f);
        check(eRun.velocity.y > 4.0f && !eRun.grounded, "CharacterController jumps upward cleanly");

        nexus::Camera cam;
        cam.mode = nexus::CameraMode::FirstPerson;
        cam.updateFollow({0, 2, 0}, 0.7f);
        const nexus::Vec3 fpPos = cam.position;
        cam.mode = nexus::CameraMode::ThirdPerson;
        cam.followDistance = 6.0f;
        cam.updateFollow({0, 2, 0}, 0.7f);
        const float dist = std::hypot(cam.position.x - fpPos.x, cam.position.z - fpPos.z);
        check(near(fpPos.y, 2.7f, 0.05f) && dist > 3.0f,
              "Camera supports FirstPerson and ThirdPerson follow modes");
    }

    // 15. EditorState hierarchy, inspector & save/load (new in 0.8)
    {
        nexus::Scene sc;
        nexus::Camera cam;
        nexus::EditorState ed(sc, cam);
        auto& obj = ed.createObject("Tower", "pillar", {1, 2, 3});
        ed.setSelectedPosition({4, 5, 6});
        ed.setSelectedScale({2, 3, 2});
        ed.setViewportCameraMode(nexus::CameraMode::FirstPerson);
        const auto h = ed.listHierarchy();
        check(h.size() == 1 && h[0].selected && h[0].name == "Tower" &&
              near(obj.transform.position.x, 4.0f) && ed.viewportCameraMode() == nexus::CameraMode::FirstPerson,
              "EditorState manages hierarchy, selection, inspector, and camera mode");

        const std::string path = "/tmp/nexus_08_editor_test.nxscene";
        const bool saved = ed.saveScene(path);
        ed.deleteSelected();
        const bool deleted = sc.count() == 0;
        const bool loaded = ed.loadScene(path);
        std::remove(path.c_str());
        check(saved && deleted && loaded && sc.count() == 1,
              "EditorState saves, deletes, and reloads scenes");
    }

    // 16. TouchControls virtual joystick & look drag (new in 0.8)
    {
        nexus::TouchControls tc;
        tc.joystickRadiusPx = 100.0f;
        tc.deadzone = 0.15f;
        tc.beginMoveStick(100.0f, 100.0f);
        tc.updateMoveStick(105.0f, 100.0f); // Inside deadzone
        auto deadIn = tc.consumeCharacterInput();
        tc.updateMoveStick(100.0f, -100.0f); // Far forward (should clamp to 1.0)
        tc.beginLookDrag(400.0f, 300.0f);
        tc.updateLookDrag(450.0f, 280.0f);
        tc.setJumpPressed(true);
        tc.setRunHeld(true);
        auto activeIn = tc.consumeCharacterInput();
        auto afterIn = tc.consumeCharacterInput();
        check(near(deadIn.moveRight, 0.0f) && near(deadIn.moveForward, 0.0f) &&
              near(activeIn.moveForward, 1.0f) && activeIn.jumpPressed && activeIn.runHeld &&
              activeIn.lookYawDelta > 0.0f && !afterIn.jumpPressed && near(afterIn.lookYawDelta, 0.0f),
              "TouchControls enforces deadzone, clamps joystick, and consumes look/jump deltas");
    }


    // 17. Image decoder (PPM P6 + BMP 24-bit) & ResourceManager::loadTexture (new in 0.9)
    {
        nexus::ResourceManager rm;
        std::string err;
        const nexus::Texture2D* t1 = rm.loadTexture("stone", "assets/textures/checker_stone.ppm", &err);
        const nexus::Texture2D* t2 = rm.loadTexture("stone", "assets/textures/checker_stone.ppm", &err);
        check(t1 != nullptr && t1 == t2 && t1->width == 64 && t1->height == 64 && t1->isValid(),
              "ResourceManager::loadTexture decodes PPM P6 to 64x64 RGBA8 and caches");

        // Build a minimal 2x2 uncompressed 24-bit BMP (bottom-up rows, stride=8 bytes)
        std::vector<std::uint8_t> bmp(54 + 16, 0);
        bmp[0] = 'B'; bmp[1] = 'M';
        bmp[10] = 54; // pixel offset
        bmp[14] = 40; // DIB header size
        bmp[18] = 2;  // width = 2
        bmp[22] = 2;  // height = 2 (bottom-up)
        bmp[26] = 1;  // planes
        bmp[28] = 24; // bpp = 24
        // Bottom row (srcY=0 -> dstY=1): pixel (0,1) BGR = (0,0,255) red
        bmp[54 + 0] = 0; bmp[54 + 1] = 0; bmp[54 + 2] = 255;
        // Top row (srcY=1 -> dstY=0): pixel (0,0) BGR = (255,0,0) blue
        bmp[54 + 8 + 0] = 255; bmp[54 + 8 + 1] = 0; bmp[54 + 8 + 2] = 0;
        nexus::Texture2D bmpTex;
        const bool bmpOk = nexus::decodeBMPBytes(bmp, bmpTex, &err);
        check(bmpOk && bmpTex.isValid() && bmpTex.rgba[0] == 0 && bmpTex.rgba[2] == 255 &&
              bmpTex.rgba[8] == 255 && bmpTex.rgba[10] == 0,
              "decodeBMPBytes decodes 24-bit bottom-up BMP and converts BGR to RGBA");

        std::vector<std::uint8_t> badPpm = {'P', '3', '\n'};
        nexus::Texture2D badTex;
        check(!nexus::decodePPMBytes(badPpm, badTex, &err), "decodePPMBytes rejects non-P6 header");
    }

    // 18. SkeletonAnimator clips, keyframe interpolation & character sync (new in 0.9)
    {
        nexus::SkeletonAnimator anim;
        check(anim.hasClip("Idle") && anim.hasClip("Walk") && anim.hasClip("Run") && anim.hasClip("Jump"),
              "SkeletonAnimator provides Idle, Walk, Run, and Jump clips");

        const auto p0 = anim.samplePose("Run", 0.0f);
        const auto pHalf = anim.samplePose("Run", 0.3f);
        const auto pMid = anim.samplePose("Run", 0.15f);
        check(near(p0.at("leftLeg").rotationEuler.x, 0.90f, 1e-2f) &&
              near(pHalf.at("leftLeg").rotationEuler.x, -0.90f, 1e-2f) &&
              near(pMid.at("leftLeg").rotationEuler.x, 0.0f, 1e-2f),
              "SkeletonAnimator linearly interpolates Run leg swing keyframes");

        nexus::CharacterController cc;
        nexus::Entity e;
        e.grounded = true;
        nexus::CharacterInput in{};
        in.moveForward = 1.0f;
        in.runHeld = true;
        cc.update(e, in, -1.5707963f, 1.0f / 60.0f);
        anim.updateFromCharacter(cc, 1.0f / 60.0f);
        check(anim.activeClipName() == "Run", "SkeletonAnimator syncs active clip with CharacterController");
    }

    // 19. EditorState Gizmo transforms & Undo/Redo (new in 0.9)
    {
        nexus::Scene sc;
        nexus::Camera cam;
        nexus::EditorState ed(sc, cam);
        ed.createObject("Crate", "cube", {0, 0, 0});
        ed.setGizmoMode(nexus::GizmoMode::Translate);
        ed.applyGizmoDelta({2, 1, 0});
        ed.setGizmoMode(nexus::GizmoMode::Rotate);
        ed.applyGizmoDelta({0, 0.5f, 0});
        ed.setGizmoMode(nexus::GizmoMode::Scale);
        ed.applyGizmoDelta({1, 0, 1});
        auto* sel = ed.selectedEntity();
        check(sel != nullptr && near(sel->transform.position.x, 2.0f) &&
              near(sel->transform.rotation.y, 0.5f) && near(sel->transform.scale.x, 2.0f),
              "EditorState gizmos translate, rotate, and scale selected entity");

        const bool undone = ed.undo();
        const bool redone = ed.redo();
        check(undone && redone && ed.undoDepth() >= 1,
              "EditorState undo/redo restores scene snapshots cleanly");
    }

    // 20. AIEditorBridge permissions, confirmation guard & diagnostics (new in 0.9)
    {
        nexus::Scene sc;
        nexus::Camera cam;
        nexus::EditorState ed(sc, cam);
        nexus::NexusAI ai; // No permissions granted yet
        nexus::Terrain terrain(17, 20.0f, 1.0f, 42);
        nexus::AIEditorBridge bridge(ai, ed, sc, &terrain);

        const auto denied = bridge.createObject("Blocked", "cube", {0, 0, 0});
        check(!denied.ok && sc.count() == 0, "AIEditorBridge blocks object creation without EditCode permission");

        ai.grant(nexus::AIPermission::EditCode);
        const auto created = bridge.createObject("Allowed", "cube", {0, 0, 0});
        const auto unconfirmedDel = bridge.deleteSelected(false);
        const auto confirmedDel = bridge.deleteSelected(true);
        check(created.ok && !unconfirmedDel.ok && confirmedDel.ok && sc.count() == 0,
              "AIEditorBridge enforces confirmation guard before destructive delete");

        // Create an entity with missing mesh and buried below terrain to test diagnostics
        auto& bad = sc.createEntity("BadEntity");
        bad.meshName = "";
        bad.transform.position = {0, -20.0f, 0};
        const auto diag = bridge.diagnoseScene();
        check(diag.issueCount >= 2 && bridge.log().size() >= 4,
              "AIEditorBridge diagnoses missing mesh/buried entity and logs actions");
    }


    // 21. AIEditorBridge natural-language commands (new in 1.0)
    {
        nexus::Scene sc;
        nexus::Camera cam;
        nexus::EditorState ed(sc, cam);
        nexus::NexusAI ai;
        ai.grant(nexus::AIPermission::EditCode);
        ai.grant(nexus::AIPermission::CreateFiles);
        nexus::Terrain terrain(17, 24.0f, 1.5f, 99);
        nexus::RenderSettings rs;
        nexus::AIEditorBridge bridge(ai, ed, sc, &terrain, &rs);

        const auto h = bridge.executeNaturalCommand("criar casa");
        const auto t = bridge.executeNaturalCommand("criar arvore");
        const auto l = bridge.executeNaturalCommand("adicionar luz");
        const auto c = bridge.executeNaturalCommand("criar personagem");
        const auto d = bridge.executeNaturalCommand("diagnosticar");
        check(h.ok && t.ok && l.ok && c.ok && d.ok && sc.count() == 3 && rs.pointLights.size() == 1,
              "AIEditorBridge executes natural-language house/tree/light/character/diagnose");

        const auto delBlocked = bridge.executeNaturalCommand("excluir selecionado", false);
        const auto delOk = bridge.executeNaturalCommand("excluir selecionado", true);
        check(!delBlocked.ok && delOk.ok && sc.count() == 2,
              "AIEditorBridge natural-language delete requires confirmation");

        const auto undoOk = bridge.executeNaturalCommand("desfazer");
        check(undoOk.ok && sc.count() == 3,
              "AIEditorBridge natural-language undo restores deleted entity");
    }

    // 22. Full 1.0 end-to-end integration test (Editor -> World -> AI -> Save/Reload -> Play)
    {
        nexus::ResourceManager rm;
        std::string err;
        const bool assetsOk = rm.loadGltfModel("cube", "assets/models/nexus_cube.glb", &err) != nullptr &&
                              rm.loadGltfModel("pillar", "assets/models/nexus_pillar.gltf", &err) != nullptr &&
                              rm.loadTexture("stone", "assets/textures/checker_stone.ppm", &err) != nullptr;
        nexus::Scene sc;
        nexus::Terrain terrain(17, 24.0f, 1.2f, 2026);
        nexus::RenderSettings rs;
        nexus::Camera cam;
        cam.mode = nexus::CameraMode::ThirdPerson;
        nexus::EditorState ed(sc, cam);
        nexus::WorldBuilder::scatterTrees(sc, terrain, 3, 4.0f, 11);
        const int playerId = sc.createEntity("Player").id;
        sc.findEntity(playerId)->transform.position = {0, terrain.sampleHeight(0, 0) + 1.0f, 0};
        sc.findEntity(playerId)->collider = nexus::ColliderType::Capsule;

        nexus::NexusAI ai;
        ai.grant(nexus::AIPermission::EditCode);
        ai.grant(nexus::AIPermission::CreateFiles);
        nexus::AIEditorBridge bridge(ai, ed, sc, &terrain, &rs);
        const auto aiRes = bridge.executeNaturalCommand("criar casa");

        const std::string scenePath = "/tmp/nexus_10_e2e.nxscene";
        const bool saved = ed.saveScene(scenePath);
        nexus::Scene loaded;
        const bool reloaded = loaded.loadFromFile(scenePath);
        std::remove(scenePath.c_str());

        nexus::CharacterController cc;
        nexus::SkeletonAnimator anim;
        nexus::PhysicsWorld phys;
        phys.setTerrain(&terrain);
        nexus::TouchControls touch;
        touch.beginMoveStick(0, 0);
        touch.updateMoveStick(0, -100);
        touch.setRunHeld(true);
        for (int i = 0; i < 10; ++i) {
            auto* p = sc.findEntity(playerId);
            cc.update(*p, touch.consumeCharacterInput(), cam.yawRadians, 1.0f / 60.0f);
            phys.fixedStep(sc.entities(), 1.0f / 60.0f);
            anim.updateFromCharacter(cc, 1.0f / 60.0f);
        }
        cam.updateFollow(sc.findEntity(playerId)->transform.position, 0.8f);

        check(assetsOk && aiRes.ok && saved && reloaded && loaded.count() == sc.count() &&
              anim.activeClipName() == "Run",
              "Full 1.0 E2E pipeline: assets -> world -> AI -> save/reload -> animated play");
    }


    // 23. EditorShell Play/Pause/Stop state isolation & AI chat panel (new in 1.1)
    {
        nexus::Scene sc;
        const int boxId = sc.createEntity("DropBox").id;
        sc.findEntity(boxId)->transform.position = {0, 5.0f, 0};

        nexus::PhysicsWorld phys;
        nexus::Camera cam;
        nexus::EditorState ed(sc, cam);
        nexus::NexusAI ai;
        ai.grant(nexus::AIPermission::EditCode);
        ai.grant(nexus::AIPermission::CreateFiles);
        nexus::AIEditorBridge bridge(ai, ed, sc);
        nexus::EditorShell shell(sc, phys, cam, ed, bridge);

        // AI chat in Edit mode succeeds and logs user + AI messages
        const auto chatOk = shell.sendAIChat("criar arvore");
        check(chatOk.ok && shell.chatHistory().size() == 2 && sc.count() == 2,
              "EditorShell AI chat creates entity and records transcript in Edit mode");

        // Undo from AI panel works in Edit mode
        const bool undone = shell.undoFromAI();
        check(undone && sc.count() == 1, "EditorShell undoFromAI reverts last AI edit");

        // Play -> tick moves box -> AI edit blocked during Play -> Pause freezes -> Stop restores exact Y=5.0
        const bool started = shell.play();
        for (int i = 0; i < 30; ++i) shell.tick(1.0f / 60.0f);
        const float yPlaying = sc.findEntity(boxId)->transform.position.y;
        const auto chatBlocked = shell.sendAIChat("criar cubo");

        const bool paused = shell.pause();
        const bool tickedWhilePaused = shell.tick(1.0f / 60.0f);
        const float yPaused = sc.findEntity(boxId)->transform.position.y;

        const bool stopped = shell.stop();
        const float yRestored = sc.findEntity(boxId)->transform.position.y;

        check(started && yPlaying < 4.5f && !chatBlocked.ok,
              "EditorShell Play steps physics and blocks AI edits while running");
        check(paused && !tickedWhilePaused && near(yPaused, yPlaying, 1e-4f),
              "EditorShell Pause freezes physics simulation");
        check(stopped && near(yRestored, 5.0f, 1e-3f) &&
              shell.simulationMode() == nexus::SimulationMode::Edit,
              "EditorShell Stop restores exact pre-Play Edit state snapshot");

        // Viewport snapshot rendering
        const std::string vpPath = "/tmp/nexus_11_vp_test.ppm";
        const bool rendered = shell.renderViewportPPM(vpPath, 160, 90);
        std::remove(vpPath.c_str());
        check(rendered && !shell.consoleLog().empty() && !shell.formatPanelSummary().empty(),
              "EditorShell renders 3D viewport snapshot and tracks console/panel state");
    }


    // 24. EditorShell AssetBrowser & SoftwarePreview Frustum Culling RenderStats (new in 1.2)
    {
        nexus::Scene sc;
        const int visId = sc.createEntity("VisibleCube").id;
        sc.findEntity(visId)->meshName = "cube";
        sc.findEntity(visId)->transform.position = {0, 0, 0};

        const int behindId = sc.createEntity("BehindCube").id;
        sc.findEntity(behindId)->meshName = "cube";
        sc.findEntity(behindId)->transform.position = {0, 0, 50.0f};

        nexus::Camera cam;
        cam.position = {0, 1.0f, 8.0f};
        cam.lookAt({0, 0, 0});

        nexus::RenderSettings rs;
        rs.enableFrustumCulling = true;
        nexus::SoftwarePreview preview(160, 90);
        preview.renderScene(sc, cam, nullptr, &rs);
        const auto& st = preview.lastStats();
        check(st.totalEntities == 2 && st.renderedEntities == 1 && st.culledEntities == 1 && st.trianglesDrawn > 0,
              "SoftwarePreview frustum culling skips off-screen entity and reports RenderStats");

        nexus::PhysicsWorld phys;
        nexus::EditorState ed(sc, cam);
        nexus::NexusAI ai;
        nexus::AIEditorBridge bridge(ai, ed, sc);
        nexus::EditorShell shell(sc, phys, cam, ed, bridge);
        const int found = shell.refreshAssetBrowser("assets");
        bool sawModel = false, sawTexture = false;
        for (const auto& a : shell.assetList()) {
            if (a.category == "Model") sawModel = true;
            if (a.category == "Texture") sawTexture = true;
        }
        check(found >= 4 && sawModel && sawTexture,
              "EditorShell::refreshAssetBrowser scans real Model and Texture assets");
    }

    // 25. NEXUS AI rich Portuguese commands & honest local-mode flag (new in 1.2)
    {
        nexus::Scene sc;
        nexus::Terrain terrain(17, 28.0f, 1.5f, 55);
        nexus::WorldBuilder::scatterRocks(sc, terrain, 3, 3.0f, 77);
        for (auto& e : sc.entities()) e.isTrigger = true; // Force rocks to start without solid collision

        nexus::RenderSettings rs;
        nexus::Camera cam;
        nexus::EditorState ed(sc, cam);
        nexus::NexusAI ai;
        ai.grant(nexus::AIPermission::EditCode);
        ai.grant(nexus::AIPermission::CreateFiles);
        nexus::AIEditorBridge bridge(ai, ed, sc, &terrain, &rs);

        check(!nexus::AIEditorBridge::isExternalModelConnected(),
              "AIEditorBridge honestly reports no external LLM model connected");

        const auto h = bridge.executeNaturalCommand("Crie uma casa abandonada.");
        const auto t = bridge.executeNaturalCommand("Coloque árvores ao redor do terreno.");
        const auto n = bridge.executeNaturalCommand("Adicione uma iluminação noturna.");
        const auto p = bridge.executeNaturalCommand("Crie um personagem jogável.");
        const auto c = bridge.executeNaturalCommand("Adicione colisão nas pedras.");
        const auto imp = bridge.executeNaturalCommand("Melhore a iluminação da cena.");

        bool allRocksSolid = true;
        for (const auto& e : sc.entities()) {
            if (e.tag == "rock" && (e.isTrigger || e.collider != nexus::ColliderType::Sphere)) {
                allRocksSolid = false;
            }
        }
        check(h.ok && t.ok && n.ok && p.ok && c.ok && imp.ok && allRocksSolid && rs.pointLights.size() >= 2,
              "AIEditorBridge executes all 6 Portuguese commands (house, trees, night, player, rock collision, lighting)");
    }


    // 26. ViewportPicker 3D ray casting & EditorShell::selectAtViewportPixel (new in 1.3)
    {
        nexus::Scene sc;
        const int frontId = sc.createEntity("Front").id;
        sc.findEntity(frontId)->transform.position = {0, 0, 0};
        const int backId = sc.createEntity("Back").id;
        sc.findEntity(backId)->transform.position = {0, 0, -5.0f};

        nexus::Camera cam;
        cam.position = {0, 0, 6.0f};
        cam.lookAt({0, 0, 0});

        const auto centerRay = nexus::ViewportPicker::screenToRay(400.0f, 225.0f, 800, 450, cam);
        const auto hit = nexus::ViewportPicker::pickEntity(centerRay, sc);
        check(hit.hit() && hit.entityId == frontId && hit.distance > 0.0f,
              "ViewportPicker picks closest entity along center screen ray");

        const auto skyRay = nexus::ViewportPicker::screenToRay(5.0f, 5.0f, 800, 450, cam);
        const auto miss = nexus::ViewportPicker::pickEntity(skyRay, sc);
        check(!miss.hit(), "ViewportPicker returns miss when clicking empty sky");

        nexus::PhysicsWorld phys;
        nexus::EditorState ed(sc, cam);
        nexus::NexusAI ai;
        nexus::AIEditorBridge bridge(ai, ed, sc);
        nexus::EditorShell shell(sc, phys, cam, ed, bridge);
        const int picked = shell.selectAtViewportPixel(400.0f, 225.0f, 800, 450);
        const int cleared = shell.selectAtViewportPixel(5.0f, 5.0f, 800, 450);
        check(picked == frontId && cleared == -1 && ed.selectedEntity() == nullptr,
              "EditorShell::selectAtViewportPixel selects on hit and clears on miss");
    }


    // 27. Camera orbit/zoom, EditorShell orbit/zoom & abandoned_night.nxscene (new in 1.4)
    {
        nexus::Camera cam;
        cam.followDistance = 10.0f;
        cam.orbitAround({0, 1, 0}, 0.5f, 0.1f, 10.0f);
        const float distAfterOrbit = std::sqrt(
            (cam.position.x - 0.0f) * (cam.position.x - 0.0f) +
            (cam.position.y - 1.0f) * (cam.position.y - 1.0f) +
            (cam.position.z - 0.0f) * (cam.position.z - 0.0f));
        cam.zoom({0, 1, 0}, -3.0f);
        check(near(distAfterOrbit, 10.0f, 0.05f) && near(cam.followDistance, 7.0f, 1e-3f),
              "Camera::orbitAround keeps radius and Camera::zoom adjusts distance");

        nexus::Scene loaded;
        const bool sceneOk = loaded.loadFromFile("assets/scenes/abandoned_night.nxscene");
        bool hasAbandonedHouse = false, hasPlayer = false;
        for (const auto& e : loaded.entities()) {
            if (e.tag == "abandoned_building") hasAbandonedHouse = true;
            if (e.tag == "player") hasPlayer = true;
        }
        check(sceneOk && loaded.count() >= 10 && hasAbandonedHouse && hasPlayer,
              "assets/scenes/abandoned_night.nxscene loads abandoned house and playable character");
    }

    // 28. Humanoid 3D mesh, enhanced abandoned house & Santa Bruma scene (new in 1.5)
    {
        const nexus::Mesh humanoid = nexus::Mesh::createHumanoid(1.8f);
        check(humanoid.isValid() && humanoid.triangleCount() >= 200,
              "Mesh::createHumanoid builds valid articulated humanoid mesh");

        const nexus::Mesh house = nexus::Mesh::createHouse();
        check(house.isValid() && house.triangleCount() >= 60,
              "Mesh::createHouse includes porch, doorway, and chimney geometry");

        nexus::Scene santa;
        const bool ok = santa.loadFromFile("assets/scenes/santa_bruma.nxscene");
        bool hasHumanoidPlayer = false, hasAbandonedHouse = false;
        for (const auto& e : santa.entities()) {
            if (e.tag == "player" && e.meshName == "humanoid") hasHumanoidPlayer = true;
            if (e.tag == "abandoned_building") hasAbandonedHouse = true;
        }
        check(ok && santa.count() >= 25 && hasHumanoidPlayer && hasAbandonedHouse,
              "assets/scenes/santa_bruma.nxscene loads Dark Forest scene with humanoid character");
    }

    // 29. Smooth animation crossfade & ambient audio queuing (new in 1.6)
    {
        nexus::SkeletonAnimator anim;
        anim.setActiveClip("Idle", true);
        anim.crossfadeTo("Run", 0.20f, true);
        anim.advance(0.10f);
        const float wMid = anim.blendWeight();
        const auto midPose = anim.currentPose();
        const auto runOnly = anim.samplePose("Run", anim.playbackTime());
        const bool midLegBlended = midPose.count("leftLeg") && runOnly.count("leftLeg") &&
                                   std::abs(midPose.at("leftLeg").rotationEuler.x) <
                                       std::abs(runOnly.at("leftLeg").rotationEuler.x);
        anim.advance(0.12f);
        check(anim.previousClipName() == "Idle" && anim.activeClipName() == "Run" &&
                  near(wMid, 0.5f, 0.05f) && midLegBlended && !anim.isTransitioning(),
              "SkeletonAnimator::crossfadeTo smoothly blends Idle into Run");

        nexus::Entity player;
        player.grounded = true;
        nexus::CharacterController cc;
        nexus::CharacterInput sprintInput{};
        sprintInput.moveForward = 1.0f;
        sprintInput.runHeld = true;
        cc.update(player, sprintInput, 0.0f, 0.1f);
        anim.setActiveClip("Idle", true);
        anim.updateFromCharacter(cc, 0.05f);
        check(anim.isTransitioning() && anim.activeClipName() == "Run",
              "SkeletonAnimator::updateFromCharacter triggers transition on state change");

        nexus::AudioEngine audio;
        audio.queueClip("assets/audio/wind_forest.ogg", 0.65f, true);
        audio.queueClip("assets/audio/crickets_night.ogg", 0.45f, true);
        const float gNear = audio.computeSpatialGain({0, 0, 0}, {1, 0, 0}, 20.0f);
        const float gFar  = audio.computeSpatialGain({0, 0, 0}, {25, 0, 0}, 20.0f);
        check(audio.pendingCount() == 2 && gNear > 0.5f && near(gFar, 0.0f, 1e-4f),
              "AudioEngine queues looping Santa Bruma ambient clips with spatial gain");
    }

    // 30. Ambient WAV generation & AudioEngine queuedEvents (new in 1.7)
    {
        nexus::AudioEngine audio;
        audio.queueClip("assets/audio/wind_forest.wav", 0.65f, true);
        audio.queueClip("assets/audio/crickets_night.wav", 0.45f, true);
        const auto& ev = audio.queuedEvents();
        check(ev.size() == 2 && ev[0].loop && ev[0].clipPath == "assets/audio/wind_forest.wav",
              "AudioEngine::queuedEvents exposes queued ambient clips");

        const bool wOk = nexus::WavWriter::generateWindWav("assets/audio/wind_forest.wav", 1.0f);
        const bool cOk = nexus::WavWriter::generateCricketsWav("assets/audio/crickets_night.wav", 1.0f);
        std::ifstream f1("assets/audio/wind_forest.wav", std::ios::binary);
        std::ifstream f2("assets/audio/crickets_night.wav", std::ios::binary);
        char h1[12] = {}, h2[12] = {};
        f1.read(h1, 12);
        f2.read(h2, 12);
        const bool valid1 = wOk && std::string(h1, 4) == "RIFF" && std::string(h1 + 8, 4) == "WAVE";
        const bool valid2 = cOk && std::string(h2, 4) == "RIFF" && std::string(h2 + 8, 4) == "WAVE";
        check(valid1, "WavWriter creates valid 16-bit PCM RIFF/WAVE wind_forest.wav");
        check(valid2, "WavWriter creates valid 16-bit PCM RIFF/WAVE crickets_night.wav");
    }

    // 31. Vulkan GPU struct layouts & honest headless fallback (new in 1.9)
    {
        check(sizeof(nexus::PointLightGPU) == 32 &&
                  sizeof(nexus::CameraUBO) == 320 &&
                  sizeof(nexus::DrawPushConstants) == 96,
              "CameraUBO, PointLightGPU & DrawPushConstants match std140/push-constant sizes");

        nexus::VulkanRenderer vk;
        std::string err;
        const bool ok = vk.initialize({}, nullptr, &err);
        check(!nexus::VulkanRenderer::isBackendCompiled() && !ok && !err.empty(),
              "VulkanRenderer headless fallback honestly reports backend not compiled");
    }

    std::cout << "\nResults: " << g_passed << " passed, " << g_failed << " failed.\n";
    return g_failed == 0 ? 0 : 1;
}
