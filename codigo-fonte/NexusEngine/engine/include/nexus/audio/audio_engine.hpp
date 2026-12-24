#pragma once
#include "nexus/math/vec3.hpp"
#include <algorithm>
#include <string>
#include <vector>

namespace nexus {

struct AudioEvent {
    std::string clipPath;
    float gain{1.0f};
    bool loop{false};
};

// Backend-agnostic audio interface (ready to bind to miniaudio/OpenAL/AAudio on Android).
// Note: no hardware audio playback backend is linked in headless builds.
class AudioEngine {
public:
    void setMasterVolume(float v) { masterVolume_ = std::clamp(v, 0.0f, 1.0f); }
    float masterVolume() const { return masterVolume_; }
    void setMuted(bool m) { muted_ = m; }
    bool isMuted() const { return muted_; }

    float computeSpatialGain(const Vec3& listenerPos, const Vec3& sourcePos, float maxDistance = 30.0f) const {
        if (muted_ || maxDistance <= 1e-4f) return 0.0f;
        const float dist = (sourcePos - listenerPos).length();
        const float att = std::clamp(1.0f - dist / maxDistance, 0.0f, 1.0f);
        return att * att * masterVolume_;
    }

    void queueClip(const std::string& path, float gain = 1.0f, bool loop = false) {
        queue_.push_back({path, std::clamp(gain, 0.0f, 1.0f) * masterVolume_, loop});
    }

    std::size_t pendingCount() const { return queue_.size(); }
    const std::vector<AudioEvent>& queuedEvents() const { return queue_; }
    void clearQueue() { queue_.clear(); }

    static bool isMiniaudioCompiled() {
#ifdef NEXUS_ENABLE_MINIAUDIO
        return true;
#else
        return false;
#endif
    }

private:
    float masterVolume_{0.8f};
    bool muted_{false};
    std::vector<AudioEvent> queue_;
};

} // namespace nexus
