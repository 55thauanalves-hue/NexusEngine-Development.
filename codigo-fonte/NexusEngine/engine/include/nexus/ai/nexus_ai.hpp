#pragma once
#include "nexus/render/terrain.hpp"
#include "nexus/scene/scene.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

enum class AIPermission : std::uint32_t {
    None        = 0,
    ReadProject = 1u << 0,
    CreateFiles = 1u << 1,
    EditCode    = 1u << 2,
    RunTests    = 1u << 3,
    FixErrors   = 1u << 4,
    ExportGame  = 1u << 5,
    All         = 0x3Fu
};

inline AIPermission operator|(AIPermission a, AIPermission b) {
    return static_cast<AIPermission>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
}

struct AIChangeRecord {
    int id{0};
    std::string timestamp;
    std::string action;
    std::string target;
    std::string summary;
    bool allowed{false};
};

struct AIActionResult {
    bool ok{false};
    std::string message;
    std::string generatedCode;
};

struct AIDiagnosticReport {
    int issueCount{0};
    std::vector<std::string> findings;
    std::vector<std::string> suggestions;
};

// Local, free, permission-controlled AI assistant with real POSIX HTTP support
// for Ollama (zero paid API required) and automatic scene Undo snapshots.
class NexusAI {
public:
    NexusAI();

    std::string backendMode() const;

    void grant(AIPermission perm);
    void revoke(AIPermission perm);
    bool hasPermission(AIPermission perm) const;
    std::uint32_t rawPermissions() const { return permissions_; }

    void confirmNextDestructiveAction();

    AIActionResult generateSceneFromPrompt(const std::string& prompt, Scene& targetScene,
                                           const Terrain* terrain = nullptr);
    AIActionResult clearSceneSafely(Scene& targetScene);
    AIActionResult undoLastSceneChange(Scene& targetScene);
    std::size_t undoDepth() const { return undoStack_.size(); }

    AIActionResult generateScript(const std::string& entityName, const std::string& behavior);
    AIDiagnosticReport runDiagnostics(const Scene& scene, const Terrain* terrain = nullptr);

    // Attempts real HTTP POST to local Ollama server; fails gracefully if unreachable.
    AIActionResult queryLocalOllama(const std::string& prompt);

    AIActionResult createFile(const std::string& path, const std::string& content);
    AIActionResult readFile(const std::string& path, std::string& outContent);
    AIActionResult requestExport(const std::string& targetPlatform);

    const std::vector<AIChangeRecord>& history() const { return history_; }
    std::string formatHistory() const;

    void setLocalEndpoint(const std::string& host, int port, const std::string& model);
    const std::string& localHost() const { return localHost_; }
    int localPort() const { return localPort_; }
    const std::string& localModel() const { return localModel_; }

private:
    void pushUndoSnapshot(const Scene& scene);
    void log(const std::string& action, const std::string& target,
             const std::string& summary, bool allowed);
    static std::string nowIso();

    std::uint32_t permissions_{static_cast<std::uint32_t>(AIPermission::ReadProject)};
    bool destructiveConfirmed_{false};
    int nextRecordId_{1};
    std::vector<AIChangeRecord> history_;
    std::vector<std::string> undoStack_;
    std::string localHost_{"127.0.0.1"};
    int localPort_{11434};
    std::string localModel_{"llama3.2:3b"};
};

} // namespace nexus
