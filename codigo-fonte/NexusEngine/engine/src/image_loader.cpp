#include "nexus/render/image_loader.hpp"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace nexus {

namespace {
std::uint16_t readU16LE(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t readU32LE(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0])
         | (static_cast<std::uint32_t>(p[1]) << 8)
         | (static_cast<std::uint32_t>(p[2]) << 16)
         | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::int32_t readI32LE(const std::uint8_t* p) {
    std::int32_t v = 0;
    const std::uint32_t u = readU32LE(p);
    std::memcpy(&v, &u, sizeof(v));
    return v;
}

bool readNextToken(const std::vector<std::uint8_t>& bytes, std::size_t& pos, std::string& outToken) {
    outToken.clear();
    while (pos < bytes.size()) {
        const unsigned char c = bytes[pos];
        if (std::isspace(c)) {
            ++pos;
        } else if (c == '#') {
            while (pos < bytes.size() && bytes[pos] != '\n') ++pos;
        } else {
            break;
        }
    }
    while (pos < bytes.size() && !std::isspace(bytes[pos]) && bytes[pos] != '#') {
        outToken.push_back(static_cast<char>(bytes[pos++]));
    }
    return !outToken.empty();
}

std::string lowerExtension(const std::string& path) {
    const auto dot = path.find_last_of('.');
    if (dot == std::string::npos) return {};
    std::string ext = path.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}
} // namespace

bool decodePPMBytes(const std::vector<std::uint8_t>& bytes, Texture2D& outTex, std::string* outError) {
    std::size_t pos = 0;
    std::string magic, wTok, hTok, maxTok;
    if (!readNextToken(bytes, pos, magic) || magic != "P6") {
        if (outError) *outError = "Invalid PPM header (expected P6 binary).";
        return false;
    }
    if (!readNextToken(bytes, pos, wTok) || !readNextToken(bytes, pos, hTok) || !readNextToken(bytes, pos, maxTok)) {
        if (outError) *outError = "Truncated PPM header metadata.";
        return false;
    }
    const int width = std::atoi(wTok.c_str());
    const int height = std::atoi(hTok.c_str());
    const int maxVal = std::atoi(maxTok.c_str());
    if (width <= 0 || height <= 0 || maxVal != 255) {
        if (outError) *outError = "Unsupported PPM dimensions or maxval (expected 255).";
        return false;
    }
    if (pos < bytes.size() && std::isspace(bytes[pos])) ++pos;

    const std::size_t rgbBytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u;
    if (pos + rgbBytes > bytes.size()) {
        if (outError) *outError = "Truncated PPM pixel payload.";
        return false;
    }

    Texture2D tex;
    tex.width = width;
    tex.height = height;
    tex.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
    const std::size_t pxCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    for (std::size_t i = 0; i < pxCount; ++i) {
        tex.rgba[i * 4 + 0] = bytes[pos + i * 3 + 0];
        tex.rgba[i * 4 + 1] = bytes[pos + i * 3 + 1];
        tex.rgba[i * 4 + 2] = bytes[pos + i * 3 + 2];
        tex.rgba[i * 4 + 3] = 255;
    }
    outTex = std::move(tex);
    return true;
}

bool decodeBMPBytes(const std::vector<std::uint8_t>& bytes, Texture2D& outTex, std::string* outError) {
    if (bytes.size() < 54 || bytes[0] != 'B' || bytes[1] != 'M') {
        if (outError) *outError = "Invalid BMP header (expected 'BM').";
        return false;
    }
    const std::uint32_t dataOffset = readU32LE(bytes.data() + 10);
    const std::int32_t width = readI32LE(bytes.data() + 18);
    const std::int32_t rawHeight = readI32LE(bytes.data() + 22);
    const std::uint16_t bpp = readU16LE(bytes.data() + 28);
    const std::uint32_t compression = readU32LE(bytes.data() + 30);

    if (width <= 0 || rawHeight == 0 || compression != 0 || (bpp != 24 && bpp != 32)) {
        if (outError) *outError = "Unsupported BMP format (expected uncompressed 24/32-bit).";
        return false;
    }

    const bool topDown = rawHeight < 0;
    const int height = topDown ? -rawHeight : rawHeight;
    const std::size_t bytesPerPx = bpp / 8;
    const std::size_t rowStride = ((static_cast<std::size_t>(width) * bytesPerPx) + 3u) & ~std::size_t{3u};
    if (static_cast<std::size_t>(dataOffset) + rowStride * static_cast<std::size_t>(height) > bytes.size()) {
        if (outError) *outError = "Truncated BMP pixel data.";
        return false;
    }

    Texture2D tex;
    tex.width = width;
    tex.height = height;
    tex.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
    for (int y = 0; y < height; ++y) {
        const int srcY = topDown ? y : (height - 1 - y);
        const std::uint8_t* row = bytes.data() + dataOffset + static_cast<std::size_t>(srcY) * rowStride;
        for (int x = 0; x < width; ++x) {
            const std::uint8_t* px = row + static_cast<std::size_t>(x) * bytesPerPx;
            const std::size_t dst = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4u;
            tex.rgba[dst + 0] = px[2]; // B -> R
            tex.rgba[dst + 1] = px[1]; // G -> G
            tex.rgba[dst + 2] = px[0]; // R -> B
            tex.rgba[dst + 3] = (bpp == 32) ? px[3] : 255;
        }
    }
    outTex = std::move(tex);
    return true;
}

bool loadTextureFile(const std::string& path, Texture2D& outTex, std::string* outError) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        if (outError) *outError = "Could not open texture file: " + path;
        return false;
    }
    const auto sz = static_cast<std::size_t>(file.tellg());
    std::vector<std::uint8_t> bytes(sz);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(sz));

    const std::string ext = lowerExtension(path);
    if (ext == ".ppm") return decodePPMBytes(bytes, outTex, outError);
    if (ext == ".bmp") return decodeBMPBytes(bytes, outTex, outError);
    if (outError) *outError = "Unsupported texture extension '" + ext + "' (supported: .ppm, .bmp; PNG/JPEG require stb_image).";
    return false;
}

} // namespace nexus
