#include "nexus/ai/nexus_ai.hpp"
#include "nexus/ai/local_http.hpp"
#include "nexus/render/world_builder.hpp"
#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <sstream>

namespace nexus {

NexusAI::NexusAI() = default;

std::string NexusAI::backendMode() const {
    return "LocalRuleEngine + POSIX HTTP Ollama client (" + localHost_ + ":"
         + std::to_string(localPort_) + ", model: " + localModel_ + ")";
}

void NexusAI::grant(AIPermission perm) {
    permissions_ |= static_cast<std::uint32_t>(perm);
    log("GRANT_PERMISSION", "permissions",
        "Granted permission mask " + std::to_string(static_cast<std::uint32_t>(perm)), true);
}

void NexusAI::revoke(AIPermission perm) {
    permissions_ &= ~static_cast<std::uint32_t>(perm);
    log("REVOKE_PERMISSION", "permissions",
        "Revoked permission mask " + std::to_string(static_cast<std::uint32_t>(perm)), true);
}

bool NexusAI::hasPermission(AIPermission perm) const {
    const auto mask = static_cast<std::uint32_t>(perm);
    return (permissions_ & mask) == mask;
}

void NexusAI::confirmNextDestructiveAction() {
    destructiveConfirmed_ = true;
    log("CONFIRM_DESTRUCTIVE", "user", "User confirmed next destructive action", true);
}

void NexusAI::pushUndoSnapshot(const Scene& scene) {
    if (undoStack_.size() >= 16) undoStack_.erase(undoStack_.begin());
    undoStack_.push_back(scene.serialize());
}

AIActionResult NexusAI::undoLastSceneChange(Scene& targetScene) {
    if (undoStack_.empty()) {
        log("UNDO_SCENE", "scene", "No snapshot available to undo", false);
        return {false, "Nenhuma alteracao anterior disponivel para desfazer.", ""};
    }
    const std::string snap = undoStack_.back();
    undoStack_.pop_back();
    if (!targetScene.deserialize(snap)) {
        log("UNDO_SCENE", "scene", "Failed to restore snapshot", false);
        return {false, "Falha ao restaurar snapshot anterior da cena.", ""};
    }
    log("UNDO_SCENE", "scene", "Restored previous scene snapshot", true);
    return {true, "Alteracao desfeita. Cena restaurada para " + std::to_string(targetScene.count()) + " entidade(s).", ""};
}

std::string NexusAI::nowIso() {
    std::time_t t = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    gmtime_s(&tmBuf, &t);
#else
    gmtime_r(&t, &tmBuf);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmBuf);
    return std::string(buf);
}

void NexusAI::log(const std::string& action, const std::string& target,
                  const std::string& summary, bool allowed) {
    history_.push_back({nextRecordId_++, nowIso(), action, target, summary, allowed});
}

namespace {
std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string escapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back(c); }
        else if (c == '\n') out += "\\n";
        else out.push_back(c);
    }
    return out;
}
} // namespace

AIActionResult NexusAI::queryLocalOllama(const std::string& prompt) {
    const std::string body = "{\"model\":\"" + escapeJson(localModel_)
                           + "\",\"prompt\":\"" + escapeJson(prompt)
                           + "\",\"stream\":false}";
    auto resp = localHttpPostJson(localHost_, localPort_, "/api/generate", body, 2);
    if (!resp.ok) {
        log("OLLAMA_QUERY", localHost_ + ":" + std::to_string(localPort_), resp.error, false);
        return {false, resp.error, ""};
    }
    log("OLLAMA_QUERY", localHost_ + ":" + std::to_string(localPort_),
        "Received " + std::to_string(resp.body.size()) + " bytes", true);
    return {true, "Resposta recebida do Ollama local.", resp.body};
}

AIActionResult NexusAI::generateSceneFromPrompt(const std::string& prompt, Scene& targetScene,
                                                const Terrain* terrain) {
    if (!hasPermission(AIPermission::EditCode)) {
        log("GENERATE_SCENE", "scene", "Denied: EditCode permission required", false);
        return {false, "Permissao negada: autorize EditCode antes de gerar ou alterar a cena.", ""};
    }

    pushUndoSnapshot(targetScene);
    const std::string p = toLower(prompt);
    std::ostringstream code;
    code << "// Gerado localmente pelo NEXUS AI (LocalRuleEngine, sem API paga)\n";
    int created = 0;

    auto addEntity = [&](const std::string& name, const Vec3& pos, const Vec3& ext,
                         const Vec3& albedo, bool isStatic, const std::string& mesh,
                         ColliderType col = ColliderType::Box, float radius = 0.5f) {
        Entity& e = targetScene.createEntity(name);
        e.transform.position = pos;
        e.halfExtents = ext;
        e.material.albedo = albedo;
        e.isStatic = isStatic;
        e.meshName = mesh;
        e.collider = col;
        e.sphereRadius = radius;
        ++created;
        code << "auto& " << name << " = scene.createEntity(\"" << name << "\");\n";
    };

    const float baseY = (terrain != nullptr) ? terrain->sampleHeight(0.0f, 0.0f) : 0.0f;

    if (p.find("jogador") != std::string::npos || p.find("player") != std::string::npos || p.find("personagem") != std::string::npos) {
        addEntity("Player", {0.0f, baseY + 2.5f, 0.0f}, {0.4f, 0.9f, 0.4f}, {0.20f, 0.52f, 0.95f}, false, "cube", ColliderType::Capsule, 0.4f);
    }
    if (p.find("esfera") != std::string::npos || p.find("bola") != std::string::npos || p.find("sphere") != std::string::npos) {
        const float bx = 1.6f, bz = -0.8f;
        const float by = (terrain != nullptr) ? terrain->sampleHeight(bx, bz) : 0.0f;
        addEntity("Ball", {bx, by + 3.8f, bz}, {0.5f, 0.5f, 0.5f}, {0.90f, 0.26f, 0.22f}, false, "sphere", ColliderType::Sphere, 0.5f);
    }
    if (p.find("caixa") != std::string::npos || p.find("box") != std::string::npos || p.find("crate") != std::string::npos) {
        const float cx = -2.2f, cz = -1.2f;
        const float cy = (terrain != nullptr) ? terrain->sampleHeight(cx, cz) : 0.0f;
        addEntity("Crate", {cx, cy + 2.0f, cz}, {0.5f, 0.5f, 0.5f}, {0.72f, 0.50f, 0.24f}, false, "cube");
    }
    if (p.find("casa") != std::string::npos || p.find("vila") != std::string::npos || p.find("house") != std::string::npos) {
        if (terrain != nullptr) {
            WorldBuilder::placeHouse(targetScene, *terrain, "House_1", -4.5f, -4.5f);
            ++created;
        } else {
            addEntity("House_1", {-4.5f, 1.0f, -4.5f}, {1.05f, 1.0f, 1.05f}, {0.78f, 0.72f, 0.62f}, true, "house");
        }
    }
    if (p.find("arvore") != std::string::npos || p.find("árvore") != std::string::npos || p.find("floresta") != std::string::npos || p.find("tree") != std::string::npos) {
        if (terrain != nullptr) created += WorldBuilder::scatterTrees(targetScene, *terrain, 6, 4.0f, 2026);
        else addEntity("Tree_1", {4.0f, 1.0f, -3.5f}, {0.32f, 1.0f, 0.32f}, {0.16f, 0.46f, 0.17f}, true, "tree");
    }
    if (p.find("rocha") != std::string::npos || p.find("pedra") != std::string::npos || p.find("rock") != std::string::npos) {
        if (terrain != nullptr) created += WorldBuilder::scatterRocks(targetScene, *terrain, 4, 3.2f, 4049);
        else addEntity("Rock_1", {3.2f, 0.5f, -1.2f}, {0.6f, 0.5f, 0.6f}, {0.46f, 0.45f, 0.44f}, true, "rock", ColliderType::Sphere, 0.65f);
    }
    if (created == 0) {
        addEntity("Player", {0.0f, baseY + 2.5f, 0.0f}, {0.4f, 0.9f, 0.4f}, {0.20f, 0.52f, 0.95f}, false, "cube", ColliderType::Capsule, 0.4f);
        addEntity("Rock_1", {3.0f, baseY + 0.5f, -1.0f}, {0.6f, 0.5f, 0.6f}, {0.46f, 0.45f, 0.44f}, true, "rock", ColliderType::Sphere, 0.65f);
    }

    log("GENERATE_SCENE", "scene", "Created " + std::to_string(created) + " entities from prompt: " + prompt, true);
    return {true, "Cena atualizada com " + std::to_string(created) + " entidade(s) via LocalRuleEngine.", code.str()};
}

AIActionResult NexusAI::clearSceneSafely(Scene& targetScene) {
    if (!hasPermission(AIPermission::EditCode)) {
        log("CLEAR_SCENE", "scene", "Denied: EditCode permission required", false);
        return {false, "Permissao negada: autorize EditCode.", ""};
    }
    if (!destructiveConfirmed_) {
        log("CLEAR_SCENE", "scene", "Denied: explicit destructive confirmation required", false);
        return {false, "Acao destrutiva bloqueada: chame confirmNextDestructiveAction() primeiro.", ""};
    }
    destructiveConfirmed_ = false;
    pushUndoSnapshot(targetScene);
    const std::size_t removed = targetScene.count();
    targetScene.clear();
    log("CLEAR_SCENE", "scene", "Cleared " + std::to_string(removed) + " entities", true);
    return {true, "Cena limpa (" + std::to_string(removed) + " entidade(s) removida(s)).", ""};
}

AIActionResult NexusAI::generateScript(const std::string& entityName, const std::string& behavior) {
    if (!hasPermission(AIPermission::EditCode)) {
        log("GENERATE_SCRIPT", entityName, "Denied: EditCode permission required", false);
        return {false, "Permissao negada: autorize EditCode para gerar scripts.", ""};
    }
    const std::string b = toLower(behavior);
    std::ostringstream code;
    code << "// Script C++ gerado pelo NEXUS AI (LocalRuleEngine) para '" << entityName << "'\n"
         << "void update_" << entityName << "(nexus::Entity& self, float dt, float time) {\n";
    if (b.find("patrulha") != std::string::npos || b.find("patrol") != std::string::npos) {
        code << "    self.velocity.x = std::sin(time * 1.2f) * 2.5f;\n";
    } else if (b.find("pulo") != std::string::npos || b.find("jump") != std::string::npos) {
        code << "    if (self.grounded) { self.velocity.y = 6.0f; self.grounded = false; }\n";
    } else if (b.find("girar") != std::string::npos || b.find("rotate") != std::string::npos) {
        code << "    self.transform.rotation.y += 1.5f * dt;\n";
    } else {
        code << "    self.velocity.x *= (1.0f - 0.5f * dt);\n";
    }
    code << "}\n";

    log("GENERATE_SCRIPT", entityName, "Generated script for behavior: " + behavior, true);
    return {true, "Script gerado localmente para " + entityName, code.str()};
}

AIDiagnosticReport NexusAI::runDiagnostics(const Scene& scene, const Terrain* terrain) {
    AIDiagnosticReport rep{};
    if (!hasPermission(AIPermission::RunTests)) {
        rep.issueCount = 1;
        rep.findings.push_back("Denied: RunTests permission required to run diagnostics.");
        log("RUN_DIAGNOSTICS", "scene", "Denied: RunTests permission required", false);
        return rep;
    }
    for (const auto& e : scene.entities()) {
        if (!e.isStatic && !e.isTrigger && e.mass <= 1e-6f) {
            ++rep.issueCount;
            rep.findings.push_back("Entity '" + e.name + "' is dynamic but has zero/invalid mass.");
            rep.suggestions.push_back("Set mass > 0.0f on '" + e.name + "' or mark isStatic = true.");
        }
        if (terrain != nullptr && !e.isStatic && !e.isTrigger) {
            const float groundY = terrain->sampleHeight(e.transform.position.x, e.transform.position.z);
            if (e.transform.position.y - e.bottomOffset() < groundY - 0.1f) {
                ++rep.issueCount;
                rep.findings.push_back("Entity '" + e.name + "' is below terrain surface.");
                rep.suggestions.push_back("Step physics or snap '" + e.name + "' above terrain.");
            }
        }
    }
    if (scene.count() > 150) {
        ++rep.issueCount;
        rep.findings.push_back("High entity count (" + std::to_string(scene.count()) + ") may reduce FPS on budget Android devices.");
        rep.suggestions.push_back("Use QualityPreset::Low and enable Frustum Culling + LOD.");
    }
    log("RUN_DIAGNOSTICS", "scene", "Completed with " + std::to_string(rep.issueCount) + " finding(s)", true);
    return rep;
}

AIActionResult NexusAI::createFile(const std::string& path, const std::string& content) {
    if (!hasPermission(AIPermission::CreateFiles)) {
        log("CREATE_FILE", path, "Denied: CreateFiles permission required", false);
        return {false, "Permissao negada: autorize CreateFiles para criar arquivos.", ""};
    }
    std::ofstream out(path);
    if (!out.is_open()) {
        log("CREATE_FILE", path, "Failed to open file for writing", true);
        return {false, "Erro ao criar arquivo: " + path, ""};
    }
    out << content;
    log("CREATE_FILE", path, "Wrote " + std::to_string(content.size()) + " bytes", true);
    return {true, "Arquivo criado: " + path, ""};
}

AIActionResult NexusAI::readFile(const std::string& path, std::string& outContent) {
    if (!hasPermission(AIPermission::ReadProject)) {
        log("READ_FILE", path, "Denied: ReadProject permission required", false);
        return {false, "Permissao negada: autorize ReadProject para ler arquivos.", ""};
    }
    std::ifstream in(path);
    if (!in.is_open()) {
        log("READ_FILE", path, "File not found", true);
        return {false, "Arquivo nao encontrado: " + path, ""};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    outContent = ss.str();
    log("READ_FILE", path, "Read " + std::to_string(outContent.size()) + " bytes", true);
    return {true, "Arquivo lido: " + path, ""};
}

AIActionResult NexusAI::requestExport(const std::string& targetPlatform) {
    if (!hasPermission(AIPermission::ExportGame)) {
        log("EXPORT_GAME", targetPlatform, "Denied: ExportGame permission required", false);
        return {false, "Permissao negada: autorize ExportGame para exportar o jogo.", ""};
    }
    log("EXPORT_GAME", targetPlatform, "Export pre-flight requested (requires NDK/SDK toolchain for APK)", true);
    return {true, "Exportacao autorizada para " + targetPlatform + ". Requer Android NDK instalado para gerar APK.", ""};
}

std::string NexusAI::formatHistory() const {
    std::ostringstream out;
    for (const auto& r : history_) {
        out << "[" << r.id << "] " << r.timestamp
            << " | " << (r.allowed ? "ALLOW" : "DENY ")
            << " | " << r.action << " -> " << r.target
            << " | " << r.summary << "\n";
    }
    return out.str();
}

void NexusAI::setLocalEndpoint(const std::string& host, int port, const std::string& model) {
    localHost_ = host;
    localPort_ = port;
    localModel_ = model;
    log("CONFIG_LOCAL_LLM", host + ":" + std::to_string(port), "Configured local model: " + model, true);
}

} // namespace nexus
