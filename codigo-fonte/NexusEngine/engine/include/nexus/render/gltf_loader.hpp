#pragma once
#include "nexus/core/entity.hpp"
#include "nexus/render/mesh.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

struct EmbeddedImageInfo {
    std::string name;
    std::string mimeType;
    int bufferView{-1};
    std::string uri;
    std::vector<std::uint8_t> bytes;
};

struct GltfAssetInfo {
    std::string version;
    std::string generator;
    bool isBinaryGLB{false};
    std::size_t binChunkBytes{0};
    int nodeCount{0};
    int meshCount{0};
    int materialCount{0};
    int imageCount{0};
    int skinCount{0};
    int animationCount{0};
    std::vector<std::string> meshNames;
    std::vector<std::string> materialNames;
    std::vector<std::string> animationNames;
    std::vector<EmbeddedImageInfo> images;
    std::vector<std::uint8_t> binBuffer;
};

// Zero-dependency glTF 2.0 (.gltf JSON + external .bin) & GLB v2 binary loader.
// Decodes real bufferViews/accessors (POSITION, NORMAL, TEXCOORD_0, indices),
// pbrMetallicRoughness material factors, and embedded image payloads from BIN.
bool parseGltfMetadata(const std::string& jsonText, GltfAssetInfo& outInfo, std::string* outError = nullptr);
bool loadGltfMetadataFile(const std::string& path, GltfAssetInfo& outInfo, std::string* outError = nullptr);
bool parseGlbBytes(const std::vector<std::uint8_t>& bytes, GltfAssetInfo& outInfo, std::string* outError = nullptr);
bool loadGlbFile(const std::string& path, GltfAssetInfo& outInfo, std::string* outError = nullptr);

bool decodeGlbMeshBytes(const std::vector<std::uint8_t>& bytes,
                        Mesh& outMesh, MaterialRef& outMaterial,
                        GltfAssetInfo* outInfo = nullptr, std::string* outError = nullptr);
bool loadGlbMeshFile(const std::string& path,
                     Mesh& outMesh, MaterialRef& outMaterial,
                     GltfAssetInfo* outInfo = nullptr, std::string* outError = nullptr);

// Loads a .gltf JSON file together with its external .bin buffer (resolved relative to gltfPath).
bool loadGltfMeshFile(const std::string& gltfPath,
                      Mesh& outMesh, MaterialRef& outMaterial,
                      GltfAssetInfo* outInfo = nullptr, std::string* outError = nullptr);

} // namespace nexus
