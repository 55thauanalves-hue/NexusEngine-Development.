#pragma once
#include <chrono>

namespace nexus {

struct FrameStats {
    float cpuFrameMs{0.0f};
    float fps{0.0f};
    int drawCalls{0};
    int visibleEntities{0};
    int culledEntities{0};
    std::size_t estimatedTriangles{0};
};

class Profiler {
public:
    void beginFrame() {
        frameStart_ = std::chrono::steady_clock::now();
        current_ = {};
    }

    void recordDraw(std::size_t triangles) {
        ++current_.drawCalls;
        ++current_.visibleEntities;
        current_.estimatedTriangles += triangles;
    }

    void recordCulled() {
        ++current_.culledEntities;
    }

    void endFrame() {
        const auto end = std::chrono::steady_clock::now();
        const float ms = std::chrono::duration<float, std::milli>(end - frameStart_).count();
        current_.cpuFrameMs = ms;
        current_.fps = (ms > 0.001f) ? (1000.0f / ms) : 9999.0f;
        last_ = current_;
    }

    const FrameStats& lastFrame() const { return last_; }

private:
    std::chrono::steady_clock::time_point frameStart_{};
    FrameStats current_{};
    FrameStats last_{};
};

} // namespace nexus
