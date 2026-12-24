#pragma once
#include "nexus/core/entity.hpp"
#include "nexus/render/mesh.hpp"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace nexus {

struct Texture2D {
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgba;

    bool isValid() const {
        return width > 0 && height > 0 && rgba.size() == static_cast<std::size_t>(width * height * 4);
    }
    std::size_t byteSize() const { return rgba.size(); }

    static Texture2D createCheckerboard(int size = 64, int tileSize = 8);
    static Texture2D createSolid(int width, int height, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255);
};

class ResourceManager {
public:
    const Mesh* loadMesh(const std::string& key, const std::string& objPath = "");
    const Mesh* loadGLB(const std::string& key, const std::string& glbPath, std::string* outError = nullptr);
    const Mesh* loadGltfModel(const std::string& key, const std::string& path, std::string* outError = nullptr);
    const Mesh* getMesh(const std::string& key) const;
    const MaterialRef* getMaterial(const std::string& key) const;
    void registerMesh(const std::string& key, Mesh mesh);
    void registerMaterial(const std::string& key, MaterialRef mat);

    const Texture2D* loadTexture(const std::string& key, const std::string& path, std::string* outError = nullptr);
    void registerTexture(const std::string& key, Texture2D tex);
    const Texture2D* getTexture(const std::string& key) const;

    std::size_t meshCount() const { return meshes_.size(); }
    std::size_t materialCount() const { return materials_.size(); }
    std::size_t textureCount() const { return textures_.size(); }
    std::size_t estimatedMemoryBytes() const;
    void clear();

private:
    std::unordered_map<std::string, Mesh> meshes_;
    std::unordered_map<std::string, MaterialRef> materials_;
    std::unordered_map<std::string, Texture2D> textures_;
};

} // namespace nexus
