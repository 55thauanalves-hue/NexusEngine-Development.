#pragma once
#include "nexus/core/resource_manager.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

// Zero-dependency image decoders converting raw binary formats to RGBA8 Texture2D.
// Supports P6 binary PPM and uncompressed 24-bit / 32-bit BMP.
// For PNG/JPEG decoding, integrate stb_image.h (MIT/Public Domain) when available.
bool decodePPMBytes(const std::vector<std::uint8_t>& bytes, Texture2D& outTex, std::string* outError = nullptr);
bool decodeBMPBytes(const std::vector<std::uint8_t>& bytes, Texture2D& outTex, std::string* outError = nullptr);
bool loadTextureFile(const std::string& path, Texture2D& outTex, std::string* outError = nullptr);

} // namespace nexus
