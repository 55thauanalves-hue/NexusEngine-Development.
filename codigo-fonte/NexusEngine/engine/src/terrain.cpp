#include "nexus/render/terrain.hpp"
#include <algorithm>
#include <cmath>

namespace nexus {

namespace {
float hash2D(int x, int z, unsigned int seed) {
    unsigned int n = static_cast<unsigned int>(x) * 374761393u
                   + static_cast<unsigned int>(z) * 668265263u
                   + seed * 1442695041u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n = n ^ (n >> 16);
    return static_cast<float>(n & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float valueNoise(float x, float z, unsigned int seed) {
    const int xi = static_cast<int>(std::floor(x));
    const int zi = static_cast<int>(std::floor(z));
    const float xf = x - static_cast<float>(xi);
    const float zf = z - static_cast<float>(zi);

    const float u = xf * xf * (3.0f - 2.0f * xf);
    const float v = zf * zf * (3.0f - 2.0f * zf);

    const float a = hash2D(xi, zi, seed);
    const float b = hash2D(xi + 1, zi, seed);
    const float c = hash2D(xi, zi + 1, seed);
    const float d = hash2D(xi + 1, zi + 1, seed);

    const float ab = a + (b - a) * u;
    const float cd = c + (d - c) * u;
    return ab + (cd - ab) * v;
}

float fbm(float x, float z, unsigned int seed) {
    float value = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    for (int octave = 0; octave < 4; ++octave) {
        value += amp * valueNoise(x * freq, z * freq, seed + static_cast<unsigned int>(octave) * 101u);
        freq *= 2.0f;
        amp *= 0.5f;
    }
    return value;
}
} // namespace

Terrain::Terrain(int resolution, float worldSize, float maxHeight, unsigned int seed)
    : resolution_(std::max(2, resolution)),
      worldSize_(std::max(1.0f, worldSize)),
      maxHeight_(maxHeight),
      heights_(static_cast<std::size_t>(resolution_ * resolution_), 0.0f) {
    const float inv = 1.0f / static_cast<float>(resolution_ - 1);
    for (int z = 0; z < resolution_; ++z) {
        for (int x = 0; x < resolution_; ++x) {
            const float nx = static_cast<float>(x) * inv * 4.0f;
            const float nz = static_cast<float>(z) * inv * 4.0f;
            // Flatten center slightly so spawn areas feel natural.
            const float dx = (static_cast<float>(x) * inv - 0.5f) * 2.0f;
            const float dz = (static_cast<float>(z) * inv - 0.5f) * 2.0f;
            const float dist = std::sqrt(dx * dx + dz * dz);
            const float flatMask = std::clamp((dist - 0.2f) / 0.6f, 0.0f, 1.0f);
            heights_[static_cast<std::size_t>(z * resolution_ + x)] = fbm(nx, nz, seed) * maxHeight_ * flatMask;
        }
    }
}

float Terrain::heightAtGrid(int gx, int gz) const {
    gx = std::clamp(gx, 0, resolution_ - 1);
    gz = std::clamp(gz, 0, resolution_ - 1);
    return heights_[static_cast<std::size_t>(gz * resolution_ + gx)];
}

float Terrain::sampleHeight(float worldX, float worldZ) const {
    const float half = worldSize_ * 0.5f;
    const float u = std::clamp((worldX + half) / worldSize_, 0.0f, 1.0f);
    const float v = std::clamp((worldZ + half) / worldSize_, 0.0f, 1.0f);

    const float fx = u * static_cast<float>(resolution_ - 1);
    const float fz = v * static_cast<float>(resolution_ - 1);
    const int x0 = static_cast<int>(std::floor(fx));
    const int z0 = static_cast<int>(std::floor(fz));
    const float tx = fx - static_cast<float>(x0);
    const float tz = fz - static_cast<float>(z0);

    const float h00 = heightAtGrid(x0, z0);
    const float h10 = heightAtGrid(x0 + 1, z0);
    const float h01 = heightAtGrid(x0, z0 + 1);
    const float h11 = heightAtGrid(x0 + 1, z0 + 1);

    const float h0 = h00 + (h10 - h00) * tx;
    const float h1 = h01 + (h11 - h01) * tx;
    return h0 + (h1 - h0) * tz;
}

Vec3 Terrain::sampleNormal(float worldX, float worldZ) const {
    const float step = worldSize_ / static_cast<float>(resolution_ - 1);
    const float hL = sampleHeight(worldX - step, worldZ);
    const float hR = sampleHeight(worldX + step, worldZ);
    const float hD = sampleHeight(worldX, worldZ - step);
    const float hU = sampleHeight(worldX, worldZ + step);
    return Vec3{hL - hR, 2.0f * step, hD - hU}.normalized();
}

Mesh Terrain::buildMesh() const {
    Mesh m;
    m.name = "terrain";
    const float half = worldSize_ * 0.5f;
    const float inv = 1.0f / static_cast<float>(resolution_ - 1);

    for (int z = 0; z < resolution_; ++z) {
        for (int x = 0; x < resolution_; ++x) {
            const float u = static_cast<float>(x) * inv;
            const float v = static_cast<float>(z) * inv;
            const float wx = -half + u * worldSize_;
            const float wz = -half + v * worldSize_;
            const float wy = heightAtGrid(x, z);
            m.vertices.push_back({{wx, wy, wz}, sampleNormal(wx, wz), u, v});
        }
    }

    for (int z = 0; z < resolution_ - 1; ++z) {
        for (int x = 0; x < resolution_ - 1; ++x) {
            const auto i0 = static_cast<std::uint32_t>(z * resolution_ + x);
            const auto i1 = i0 + 1;
            const auto i2 = i0 + static_cast<std::uint32_t>(resolution_);
            const auto i3 = i2 + 1;
            m.indices.push_back(i0);
            m.indices.push_back(i2);
            m.indices.push_back(i1);
            m.indices.push_back(i1);
            m.indices.push_back(i2);
            m.indices.push_back(i3);
        }
    }
    return m;
}

} // namespace nexus
