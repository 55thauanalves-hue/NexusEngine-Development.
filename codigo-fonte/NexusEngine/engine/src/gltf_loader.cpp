#include "nexus/render/gltf_loader.hpp"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace nexus {

namespace {
constexpr std::uint32_t kGlbMagic = 0x46546C67u;     // "glTF"
constexpr std::uint32_t kGlbChunkJson = 0x4E4F534Au; // "JSON"
constexpr std::uint32_t kGlbChunkBin  = 0x004E4942u; // "BIN\0"

std::uint32_t readU32LE(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0])
         | (static_cast<std::uint32_t>(p[1]) << 8)
         | (static_cast<std::uint32_t>(p[2]) << 16)
         | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::uint16_t readU16LE(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

float readF32LE(const std::uint8_t* p) {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof(float));
    return v;
}

std::string parentDirectory(const std::string& path) {
    const auto slash = path.find_last_of("/\\");
    if (slash == std::string::npos) return {};
    return path.substr(0, slash + 1);
}

std::string extractJsonStringAfter(const std::string& src, std::size_t start, const std::string& key) {
    const std::string needle = "\"" + key + "\"";
    const auto pos = src.find(needle, start);
    if (pos == std::string::npos) return {};
    const auto colon = src.find(':', pos + needle.size());
    if (colon == std::string::npos) return {};
    const auto q1 = src.find('"', colon + 1);
    if (q1 == std::string::npos) return {};
    const auto q2 = src.find('"', q1 + 1);
    if (q2 == std::string::npos) return {};
    return src.substr(q1 + 1, q2 - q1 - 1);
}

bool extractJsonInt(const std::string& src, const std::string& key, int& outVal) {
    const std::string needle = "\"" + key + "\"";
    const auto pos = src.find(needle);
    if (pos == std::string::npos) return false;
    auto colon = src.find(':', pos + needle.size());
    if (colon == std::string::npos) return false;
    ++colon;
    while (colon < src.size() && std::isspace(static_cast<unsigned char>(src[colon]))) ++colon;
    char* endPtr = nullptr;
    const long v = std::strtol(src.c_str() + colon, &endPtr, 10);
    if (endPtr == src.c_str() + colon) return false;
    outVal = static_cast<int>(v);
    return true;
}

bool extractJsonFloat(const std::string& src, const std::string& key, float& outVal) {
    const std::string needle = "\"" + key + "\"";
    const auto pos = src.find(needle);
    if (pos == std::string::npos) return false;
    auto colon = src.find(':', pos + needle.size());
    if (colon == std::string::npos) return false;
    ++colon;
    while (colon < src.size() && std::isspace(static_cast<unsigned char>(src[colon]))) ++colon;
    char* endPtr = nullptr;
    const float v = std::strtof(src.c_str() + colon, &endPtr);
    if (endPtr == src.c_str() + colon) return false;
    outVal = v;
    return true;
}

std::vector<std::string> splitArrayObjects(const std::string& src, const std::string& sectionKey) {
    std::vector<std::string> out;
    const std::string needle = "\"" + sectionKey + "\"";
    const auto keyPos = src.find(needle);
    if (keyPos == std::string::npos) return out;
    const auto arrStart = src.find('[', keyPos + needle.size());
    if (arrStart == std::string::npos) return out;

    int depth = 0;
    std::size_t objStart = 0;
    for (std::size_t i = arrStart; i < src.size(); ++i) {
        const char c = src[i];
        if (c == '[') {
            ++depth;
        } else if (c == ']') {
            --depth;
            if (depth == 0) break;
        } else if (c == '{') {
            if (depth == 1) objStart = i;
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 1) {
                out.push_back(src.substr(objStart, i - objStart + 1));
            }
        }
    }
    return out;
}

int countArrayObjects(const std::string& src, const std::string& sectionKey, std::vector<std::string>* outNames) {
    const auto objs = splitArrayObjects(src, sectionKey);
    if (outNames) {
        for (std::size_t i = 0; i < objs.size(); ++i) {
            const std::string name = extractJsonStringAfter(objs[i], 0, "name");
            outNames->push_back(name.empty() ? (sectionKey + "_" + std::to_string(i + 1)) : name);
        }
    }
    return static_cast<int>(objs.size());
}

struct BufferViewDesc {
    std::size_t byteOffset{0};
    std::size_t byteLength{0};
    std::size_t byteStride{0};
};

struct AccessorDesc {
    int bufferView{-1};
    std::size_t byteOffset{0};
    int componentType{0};
    int count{0};
    std::string type;
};

bool extractGlbChunks(const std::vector<std::uint8_t>& bytes, std::string& outJson,
                      std::vector<std::uint8_t>& outBin, std::string* outError) {
    if (bytes.size() < 20) {
        if (outError) *outError = "GLB file too small for header + first chunk.";
        return false;
    }
    const std::uint32_t magic = readU32LE(bytes.data() + 0);
    const std::uint32_t version = readU32LE(bytes.data() + 4);
    const std::uint32_t totalLen = readU32LE(bytes.data() + 8);
    if (magic != kGlbMagic || version != 2) {
        if (outError) *outError = "Invalid GLB header (expected glTF v2).";
        return false;
    }
    if (totalLen > bytes.size()) {
        if (outError) *outError = "Truncated GLB file.";
        return false;
    }

    std::size_t offset = 12;
    while (offset + 8 <= totalLen) {
        const std::uint32_t chunkLen = readU32LE(bytes.data() + offset);
        const std::uint32_t chunkType = readU32LE(bytes.data() + offset + 4);
        offset += 8;
        if (offset + chunkLen > totalLen) {
            if (outError) *outError = "Truncated GLB chunk.";
            return false;
        }
        if (chunkType == kGlbChunkJson) {
            outJson.assign(reinterpret_cast<const char*>(bytes.data() + offset), chunkLen);
        } else if (chunkType == kGlbChunkBin) {
            outBin.assign(bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                          bytes.begin() + static_cast<std::ptrdiff_t>(offset + chunkLen));
        }
        offset += chunkLen;
    }

    if (outJson.empty()) {
        if (outError) *outError = "GLB file missing JSON chunk.";
        return false;
    }
    return true;
}

bool decodeGltfJsonAndBin(const std::string& json, std::vector<std::uint8_t> bin, bool isGLB,
                          Mesh& outMesh, MaterialRef& outMaterial,
                          GltfAssetInfo* outInfo, std::string* outError) {
    GltfAssetInfo info{};
    if (!parseGltfMetadata(json, info, outError)) return false;
    info.isBinaryGLB = isGLB;
    info.binChunkBytes = bin.size();

    if (bin.empty()) {
        if (outError) *outError = "glTF/GLB asset has empty binary buffer.";
        return false;
    }

    // Parse bufferViews
    const auto bvObjs = splitArrayObjects(json, "bufferViews");
    std::vector<BufferViewDesc> bvs(bvObjs.size());
    for (std::size_t i = 0; i < bvObjs.size(); ++i) {
        int off = 0, len = 0, stride = 0;
        extractJsonInt(bvObjs[i], "byteOffset", off);
        extractJsonInt(bvObjs[i], "byteLength", len);
        extractJsonInt(bvObjs[i], "byteStride", stride);
        if (off < 0 || len <= 0) {
            if (outError) *outError = "Invalid bufferView bounds.";
            return false;
        }
        bvs[i] = {static_cast<std::size_t>(off), static_cast<std::size_t>(len), static_cast<std::size_t>(stride)};
    }

    // Parse embedded / referenced images from JSON + BIN bufferView
    const auto imgObjs = splitArrayObjects(json, "images");
    for (std::size_t i = 0; i < imgObjs.size(); ++i) {
        EmbeddedImageInfo img{};
        img.name = extractJsonStringAfter(imgObjs[i], 0, "name");
        if (img.name.empty()) img.name = "image_" + std::to_string(i + 1);
        img.mimeType = extractJsonStringAfter(imgObjs[i], 0, "mimeType");
        img.uri = extractJsonStringAfter(imgObjs[i], 0, "uri");
        int bvIdx = -1;
        if (extractJsonInt(imgObjs[i], "bufferView", bvIdx) &&
            bvIdx >= 0 && bvIdx < static_cast<int>(bvs.size())) {
            img.bufferView = bvIdx;
            const auto& bv = bvs[static_cast<std::size_t>(bvIdx)];
            if (bv.byteOffset + bv.byteLength <= bin.size()) {
                img.bytes.assign(bin.begin() + static_cast<std::ptrdiff_t>(bv.byteOffset),
                                 bin.begin() + static_cast<std::ptrdiff_t>(bv.byteOffset + bv.byteLength));
            }
        }
        info.images.push_back(std::move(img));
    }
    info.imageCount = static_cast<int>(info.images.size());

    // Parse accessors
    const auto accObjs = splitArrayObjects(json, "accessors");
    std::vector<AccessorDesc> accs(accObjs.size());
    for (std::size_t i = 0; i < accObjs.size(); ++i) {
        int bv = -1, off = 0, comp = 0, cnt = 0;
        extractJsonInt(accObjs[i], "bufferView", bv);
        extractJsonInt(accObjs[i], "byteOffset", off);
        extractJsonInt(accObjs[i], "componentType", comp);
        extractJsonInt(accObjs[i], "count", cnt);
        if (bv < 0 || bv >= static_cast<int>(bvs.size()) || off < 0 || cnt <= 0) {
            if (outError) *outError = "Invalid accessor definition or bufferView index.";
            return false;
        }
        accs[i] = {bv, static_cast<std::size_t>(off), comp, cnt, extractJsonStringAfter(accObjs[i], 0, "type")};
    }

    // Parse first mesh primitive indices (POSITION, NORMAL, TEXCOORD_0, indices)
    int posIdx = -1, nrmIdx = -1, uvIdx = -1, indIdx = -1;
    extractJsonInt(json, "POSITION", posIdx);
    extractJsonInt(json, "NORMAL", nrmIdx);
    extractJsonInt(json, "TEXCOORD_0", uvIdx);
    extractJsonInt(json, "indices", indIdx);

    if (posIdx < 0 || posIdx >= static_cast<int>(accs.size())) {
        if (outError) *outError = "glTF/GLB mesh missing valid POSITION accessor.";
        return false;
    }

    const AccessorDesc& posAcc = accs[static_cast<std::size_t>(posIdx)];
    const BufferViewDesc& posBV = bvs[static_cast<std::size_t>(posAcc.bufferView)];
    const std::size_t posStride = posBV.byteStride ? posBV.byteStride : 12;
    const std::size_t posStart = posBV.byteOffset + posAcc.byteOffset;
    if (posAcc.componentType != 5126 || posAcc.type != "VEC3" ||
        posStart + static_cast<std::size_t>(posAcc.count) * posStride > bin.size()) {
        if (outError) *outError = "POSITION accessor out of bounds or unsupported format.";
        return false;
    }

    Mesh mesh{};
    mesh.name = info.meshNames.empty() ? "gltf_mesh" : info.meshNames[0];
    mesh.vertices.resize(static_cast<std::size_t>(posAcc.count));
    for (int i = 0; i < posAcc.count; ++i) {
        const std::uint8_t* p = bin.data() + posStart + static_cast<std::size_t>(i) * posStride;
        mesh.vertices[static_cast<std::size_t>(i)].position = {
            readF32LE(p + 0), readF32LE(p + 4), readF32LE(p + 8)
        };
    }

    bool hasNormals = false;
    if (nrmIdx >= 0 && nrmIdx < static_cast<int>(accs.size())) {
        const AccessorDesc& nAcc = accs[static_cast<std::size_t>(nrmIdx)];
        const BufferViewDesc& nBV = bvs[static_cast<std::size_t>(nAcc.bufferView)];
        const std::size_t nStride = nBV.byteStride ? nBV.byteStride : 12;
        const std::size_t nStart = nBV.byteOffset + nAcc.byteOffset;
        if (nAcc.componentType == 5126 && nAcc.count == posAcc.count &&
            nStart + static_cast<std::size_t>(nAcc.count) * nStride <= bin.size()) {
            for (int i = 0; i < nAcc.count; ++i) {
                const std::uint8_t* p = bin.data() + nStart + static_cast<std::size_t>(i) * nStride;
                mesh.vertices[static_cast<std::size_t>(i)].normal = {
                    readF32LE(p + 0), readF32LE(p + 4), readF32LE(p + 8)
                };
            }
            hasNormals = true;
        }
    }

    if (uvIdx >= 0 && uvIdx < static_cast<int>(accs.size())) {
        const AccessorDesc& uAcc = accs[static_cast<std::size_t>(uvIdx)];
        const BufferViewDesc& uBV = bvs[static_cast<std::size_t>(uAcc.bufferView)];
        const std::size_t uStride = uBV.byteStride ? uBV.byteStride : 8;
        const std::size_t uStart = uBV.byteOffset + uAcc.byteOffset;
        if (uAcc.componentType == 5126 && uAcc.count == posAcc.count &&
            uStart + static_cast<std::size_t>(uAcc.count) * uStride <= bin.size()) {
            for (int i = 0; i < uAcc.count; ++i) {
                const std::uint8_t* p = bin.data() + uStart + static_cast<std::size_t>(i) * uStride;
                mesh.vertices[static_cast<std::size_t>(i)].u = readF32LE(p + 0);
                mesh.vertices[static_cast<std::size_t>(i)].v = readF32LE(p + 4);
            }
        }
    }

    if (indIdx >= 0 && indIdx < static_cast<int>(accs.size())) {
        const AccessorDesc& iAcc = accs[static_cast<std::size_t>(indIdx)];
        const BufferViewDesc& iBV = bvs[static_cast<std::size_t>(iAcc.bufferView)];
        const std::size_t iStart = iBV.byteOffset + iAcc.byteOffset;
        mesh.indices.reserve(static_cast<std::size_t>(iAcc.count));
        if (iAcc.componentType == 5123) { // UNSIGNED_SHORT
            if (iStart + static_cast<std::size_t>(iAcc.count) * 2 > bin.size()) {
                if (outError) *outError = "Index accessor (u16) out of bounds.";
                return false;
            }
            for (int i = 0; i < iAcc.count; ++i) {
                mesh.indices.push_back(readU16LE(bin.data() + iStart + static_cast<std::size_t>(i) * 2));
            }
        } else if (iAcc.componentType == 5125) { // UNSIGNED_INT
            if (iStart + static_cast<std::size_t>(iAcc.count) * 4 > bin.size()) {
                if (outError) *outError = "Index accessor (u32) out of bounds.";
                return false;
            }
            for (int i = 0; i < iAcc.count; ++i) {
                mesh.indices.push_back(readU32LE(bin.data() + iStart + static_cast<std::size_t>(i) * 4));
            }
        } else if (iAcc.componentType == 5121) { // UNSIGNED_BYTE
            if (iStart + static_cast<std::size_t>(iAcc.count) > bin.size()) {
                if (outError) *outError = "Index accessor (u8) out of bounds.";
                return false;
            }
            for (int i = 0; i < iAcc.count; ++i) {
                mesh.indices.push_back(bin[iStart + static_cast<std::size_t>(i)]);
            }
        } else {
            if (outError) *outError = "Unsupported index componentType.";
            return false;
        }
    } else {
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            mesh.indices.push_back(static_cast<std::uint32_t>(i));
        }
    }

    if (!mesh.isValid()) {
        if (outError) *outError = "Decoded glTF/GLB mesh has invalid triangle list.";
        return false;
    }
    if (!hasNormals) {
        mesh.recomputeNormals();
    }

    // Parse PBR metallic-roughness material factors
    MaterialRef mat{};
    const auto matObjs = splitArrayObjects(json, "materials");
    if (!matObjs.empty()) {
        const std::string& m = matObjs[0];
        const auto bcPos = m.find("\"baseColorFactor\"");
        if (bcPos != std::string::npos) {
            const auto br = m.find('[', bcPos);
            if (br != std::string::npos) {
                char* p = const_cast<char*>(m.c_str() + br + 1);
                char* end = nullptr;
                const float r = std::strtof(p, &end); if (end != p) { mat.albedo.x = r; p = end; if (*p == ',') ++p; }
                const float g = std::strtof(p, &end); if (end != p) { mat.albedo.y = g; p = end; if (*p == ',') ++p; }
                const float b = std::strtof(p, &end); if (end != p) { mat.albedo.z = b; }
            }
        }
        extractJsonFloat(m, "metallicFactor", mat.metallic);
        extractJsonFloat(m, "roughnessFactor", mat.roughness);
    }

    outMesh = std::move(mesh);
    outMaterial = mat;
    if (outInfo) {
        info.binBuffer = std::move(bin);
        *outInfo = std::move(info);
    }
    return true;
}
} // namespace

bool parseGltfMetadata(const std::string& jsonText, GltfAssetInfo& outInfo, std::string* outError) {
    if (jsonText.find("\"asset\"") == std::string::npos) {
        if (outError) *outError = "Invalid glTF JSON: missing \"asset\" block.";
        return false;
    }
    GltfAssetInfo info{};
    info.version = extractJsonStringAfter(jsonText, 0, "version");
    info.generator = extractJsonStringAfter(jsonText, 0, "generator");
    if (info.version.empty()) {
        if (outError) *outError = "Invalid glTF JSON: missing asset.version.";
        return false;
    }
    info.nodeCount = countArrayObjects(jsonText, "nodes", nullptr);
    info.meshCount = countArrayObjects(jsonText, "meshes", &info.meshNames);
    info.materialCount = countArrayObjects(jsonText, "materials", &info.materialNames);
    info.imageCount = countArrayObjects(jsonText, "images", nullptr);
    info.skinCount = countArrayObjects(jsonText, "skins", nullptr);
    info.animationCount = countArrayObjects(jsonText, "animations", &info.animationNames);
    outInfo = std::move(info);
    return true;
}

bool loadGltfMetadataFile(const std::string& path, GltfAssetInfo& outInfo, std::string* outError) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (outError) *outError = "Could not open glTF file: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    return parseGltfMetadata(ss.str(), outInfo, outError);
}

bool parseGlbBytes(const std::vector<std::uint8_t>& bytes, GltfAssetInfo& outInfo, std::string* outError) {
    std::string jsonChunk;
    std::vector<std::uint8_t> binChunk;
    if (!extractGlbChunks(bytes, jsonChunk, binChunk, outError)) return false;
    if (!parseGltfMetadata(jsonChunk, outInfo, outError)) return false;
    outInfo.isBinaryGLB = true;
    outInfo.binChunkBytes = binChunk.size();
    outInfo.binBuffer = std::move(binChunk);
    return true;
}

bool loadGlbFile(const std::string& path, GltfAssetInfo& outInfo, std::string* outError) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        if (outError) *outError = "Could not open GLB file: " + path;
        return false;
    }
    const auto sz = static_cast<std::size_t>(file.tellg());
    std::vector<std::uint8_t> bytes(sz);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(sz));
    return parseGlbBytes(bytes, outInfo, outError);
}

bool decodeGlbMeshBytes(const std::vector<std::uint8_t>& bytes,
                        Mesh& outMesh, MaterialRef& outMaterial,
                        GltfAssetInfo* outInfo, std::string* outError) {
    std::string json;
    std::vector<std::uint8_t> bin;
    if (!extractGlbChunks(bytes, json, bin, outError)) return false;
    return decodeGltfJsonAndBin(json, std::move(bin), true, outMesh, outMaterial, outInfo, outError);
}

bool loadGlbMeshFile(const std::string& path,
                     Mesh& outMesh, MaterialRef& outMaterial,
                     GltfAssetInfo* outInfo, std::string* outError) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        if (outError) *outError = "Could not open GLB file: " + path;
        return false;
    }
    const auto sz = static_cast<std::size_t>(file.tellg());
    std::vector<std::uint8_t> bytes(sz);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(sz));
    return decodeGlbMeshBytes(bytes, outMesh, outMaterial, outInfo, outError);
}

bool loadGltfMeshFile(const std::string& gltfPath,
                      Mesh& outMesh, MaterialRef& outMaterial,
                      GltfAssetInfo* outInfo, std::string* outError) {
    std::ifstream jsonFile(gltfPath);
    if (!jsonFile.is_open()) {
        if (outError) *outError = "Could not open glTF file: " + gltfPath;
        return false;
    }
    std::ostringstream ss;
    ss << jsonFile.rdbuf();
    const std::string json = ss.str();

    const auto bufObjs = splitArrayObjects(json, "buffers");
    if (bufObjs.empty()) {
        if (outError) *outError = "glTF file missing buffers entry.";
        return false;
    }
    const std::string uri = extractJsonStringAfter(bufObjs[0], 0, "uri");
    if (uri.empty()) {
        if (outError) *outError = "glTF buffer missing external URI.";
        return false;
    }
    if (uri.rfind("data:", 0) == 0) {
        if (outError) *outError = "Base64 data URIs are not yet supported; use external .bin or .glb.";
        return false;
    }

    const std::string binPath = parentDirectory(gltfPath) + uri;
    std::ifstream binFile(binPath, std::ios::binary | std::ios::ate);
    if (!binFile.is_open()) {
        if (outError) *outError = "Could not open external glTF buffer: " + binPath;
        return false;
    }
    const auto sz = static_cast<std::size_t>(binFile.tellg());
    std::vector<std::uint8_t> bin(sz);
    binFile.seekg(0);
    binFile.read(reinterpret_cast<char*>(bin.data()), static_cast<std::streamsize>(sz));

    return decodeGltfJsonAndBin(json, std::move(bin), false, outMesh, outMaterial, outInfo, outError);
}

} // namespace nexus
