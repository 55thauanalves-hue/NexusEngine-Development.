#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace nexus {

// Zero-dependency 16-bit mono PCM WAV writer used to produce real playable
// ambient audio files for DARK FOREST: Santa Bruma.
class WavWriter {
public:
    static bool writeMono16(const std::string& path,
                            const std::vector<float>& samples,
                            std::uint32_t sampleRate = 22050) {
        std::ofstream out(path, std::ios::binary);
        if (!out.is_open()) return false;

        const std::uint16_t numChannels = 1;
        const std::uint16_t bitsPerSample = 16;
        const std::uint32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
        const std::uint16_t blockAlign = numChannels * (bitsPerSample / 8);
        const std::uint32_t dataSize = static_cast<std::uint32_t>(samples.size()) * 2u;
        const std::uint32_t riffSize = 36u + dataSize;

        auto writeU32 = [&](std::uint32_t v) {
            out.write(reinterpret_cast<const char*>(&v), 4);
        };
        auto writeU16 = [&](std::uint16_t v) {
            out.write(reinterpret_cast<const char*>(&v), 2);
        };

        out.write("RIFF", 4);
        writeU32(riffSize);
        out.write("WAVE", 4);
        out.write("fmt ", 4);
        writeU32(16u);
        writeU16(1u); // PCM
        writeU16(numChannels);
        writeU32(sampleRate);
        writeU32(byteRate);
        writeU16(blockAlign);
        writeU16(bitsPerSample);
        out.write("data", 4);
        writeU32(dataSize);

        for (float s : samples) {
            const float c = std::clamp(s, -1.0f, 1.0f);
            const auto v = static_cast<std::int16_t>(c * 32767.0f);
            out.write(reinterpret_cast<const char*>(&v), 2);
        }
        return out.good();
    }

    static bool generateWindWav(const std::string& path, float durationSec = 2.0f, std::uint32_t sampleRate = 22050) {
        const std::size_t n = static_cast<std::size_t>(durationSec * static_cast<float>(sampleRate));
        std::vector<float> buf(n, 0.0f);
        std::uint32_t rng = 1337u;
        float lp = 0.0f;
        for (std::size_t i = 0; i < n; ++i) {
            rng = rng * 1664525u + 1013904223u;
            const float white = (static_cast<float>((rng >> 8) & 0xFFFFu) / 32768.0f) - 1.0f;
            lp = lp * 0.96f + white * 0.04f;
            const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
            const float swell = 0.45f + 0.35f * std::sin(t * 2.0f * 3.14159265f * 0.5f);
            buf[i] = lp * swell * 0.7f;
        }
        return writeMono16(path, buf, sampleRate);
    }

    static bool generateCricketsWav(const std::string& path, float durationSec = 2.0f, std::uint32_t sampleRate = 22050) {
        const std::size_t n = static_cast<std::size_t>(durationSec * static_cast<float>(sampleRate));
        std::vector<float> buf(n, 0.0f);
        constexpr float kTwoPi = 6.28318530718f;
        for (std::size_t i = 0; i < n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
            const float pulse = std::max(0.0f, std::sin(kTwoPi * 3.0f * t));
            const float env = std::pow(pulse, 6.0f);
            const float chirp = std::sin(kTwoPi * 4200.0f * t) * 0.6f + std::sin(kTwoPi * 4400.0f * t) * 0.4f;
            buf[i] = chirp * env * 0.14f;
        }
        return writeMono16(path, buf, sampleRate);
    }
};

} // namespace nexus
