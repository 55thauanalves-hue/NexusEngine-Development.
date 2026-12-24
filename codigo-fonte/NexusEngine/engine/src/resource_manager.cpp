#include "nexus/core/resource_manager.hpp"
#include "nexus/core/logger.hpp"
#include "nexus/render/gltf_loader.hpp"
#include "nexus/render/image_loader.hpp"

namespace nexus {

Texture2D Texture2D::createCheckerboard(int size, int tileSize) {
    Texture2D tex;
    tex.width = size > 0 ? size : 64;
    tex.height = size > 0 ? size : 64;
    const int ts = tileSize > 0 ? tileSize : 8;
    tex.rgba.resize(static_cast<std::size_t>(tex.width * tex.height * 4), 255);
    for (int y = 0; y < tex.height; ++y) {
        for (int x = 0; x < tex.width; ++x) {
            const bool white = (((x / ts) + (y / ts)) % 2) == 0;
            const std::uint8_t v = white ? 225 : 70;
            const auto idx = static_cast<std::size_t>((y * tex.width + x) * 4);
            tex.rgba[idx + 0] = v;
            tex.rgba[idx + 1] = v;
            tex.rgba[idx + 2] = v;
            tex.rgba[idx + 3] = 255;
        }
    }
    return tex;
}

Texture2D Texture2D::createSolid(int width, int height, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    Texture2D tex;
    tex.width = width > 0 ? width : 1;
    tex.height = height > 0 ? height : 1;
    tex.rgba.resize(static_cast<std::size_t>(tex.width * tex.height * 4));
    for (int i = 0; i < tex.width * tex.height; ++i) {
        tex.rgba[static_cast<std::size_t>(i * 4 + 0)] = r;
        tex.rgba[static_cast<std::size_t>(i * 4 + 1)] = g;
        tex.rgba[static_cast<std::size_t>(i * 4 + 2)] = b;
        tex.rgba[static_cast<std::size_t>(i * 4 + 3)] = a;
    }
    return tex;
}

void ResourceManager::registerMesh(const std::string& key, Mesh mesh) {
    meshes_[key] = std::move(mesh);
}

void ResourceManager::registerMaterial(const std::string& key, MaterialRef mat) {
    materials_[key] = mat;
}

const Mesh* ResourceManager::getMesh(const std::string& key) const {
    auto it = meshes_.find(key);
    return (it != meshes_.end()) ? &it->second : nullptr;
}

const MaterialRef* ResourceManager::getMaterial(const std::string& key) const {
    auto it = materials_.find(key);
    return (it != materials_.end()) ? &it->second : nullptr;
}

const Mesh* ResourceManager::loadGLB(const std::string& key, const std::string& glbPath, std::string* outError) {
    if (const Mesh* existing = getMesh(key)) return existing;
    Mesh mesh{};
    MaterialRef mat{};
    GltfAssetInfo info{};
    if (!loadGlbMeshFile(glbPath, mesh, mat, &info, outError)) {
        if (outError) Logger::instance().error("Resources", *outError);
        return nullptr;
    }
    meshes_[key] = std::move(mesh);
    materials_[key] = mat;
    Logger::instance().info("Resources", "Loaded GLB mesh '" + key + "' (" +
                            std::to_string(meshes_[key].triangleCount()) + " tris)");
    return &meshes_[key];
}

const Mesh* ResourceManager::loadGltfModel(const std::string& key, const std::string& path, std::string* outError) {
    if (const Mesh* existing = getMesh(key)) return existing;
    const bool isGlb = path.size() >= 4 && path.substr(path.size() - 4) == ".glb";
    if (isGlb) return loadGLB(key, path, outError);

    Mesh mesh{};
    MaterialRef mat{};
    GltfAssetInfo info{};
    if (!loadGltfMeshFile(path, mesh, mat, &info, outError)) {
        if (outError) Logger::instance().error("Resources", *outError);
        return nullptr;
    }
    meshes_[key] = std::move(mesh);
    materials_[key] = mat;
    Logger::instance().info("Resources", "Loaded glTF mesh '" + key + "' (" +
                            std::to_string(meshes_[key].triangleCount()) + " tris)");
    return &meshes_[key];
}

const Mesh* ResourceManager::loadMesh(const std::string& key, const std::string& objPath) {
    if (const Mesh* existing = getMesh(key)) return existing;
    if (!objPath.empty()) {
        Mesh m;
        std::string err;
        if (Mesh::loadOBJ(objPath, m, &err)) {
            meshes_[key] = std::move(m);
            Logger::instance().info("Resources", "Loaded OBJ mesh: " + key);
            return &meshes_[key];
        }
        Logger::instance().warn("Resources", err);
    }
    if (key == "cube") meshes_[key] = Mesh::createCube(1.0f);
    else if (key == "sphere") meshes_[key] = Mesh::createSphere(0.5f, 10, 14);
    else if (key == "tree") meshes_[key] = Mesh::createTree();
    else if (key == "rock") meshes_[key] = Mesh::createRock(0.8f);
    else if (key == "house") meshes_[key] = Mesh::createHouse();
    else return nullptr;
    return &meshes_[key];
}

const Texture2D* ResourceManager::loadTexture(const std::string& key, const std::string& path, std::string* outError) {
    if (const Texture2D* existing = getTexture(key)) return existing;
    Texture2D tex{};
    if (!loadTextureFile(path, tex, outError)) {
        if (outError) Logger::instance().error("Resources", *outError);
        return nullptr;
    }
    textures_[key] = std::move(tex);
    Logger::instance().info("Resources", "Loaded texture '" + key + "' (" +
                            std::to_string(textures_[key].width) + "x" +
                            std::to_string(textures_[key].height) + ")");
    return &textures_[key];
}

void ResourceManager::registerTexture(const std::string& key, Texture2D tex) {
    textures_[key] = std::move(tex);
}

const Texture2D* ResourceManager::getTexture(const std::string& key) const {
    auto it = textures_.find(key);
    return (it != textures_.end()) ? &it->second : nullptr;
}

std::size_t ResourceManager::estimatedMemoryBytes() const {
    std::size_t total = 0;
    for (const auto& kv : meshes_) {
        total += kv.second.vertices.size() * sizeof(Vertex);
        total += kv.second.indices.size() * sizeof(std::uint32_t);
    }
    total += materials_.size() * sizeof(MaterialRef);
    for (const auto& kv : textures_) {
        total += kv.second.byteSize();
    }
    return total;
}

void ResourceManager::clear() {
    meshes_.clear();
    materials_.clear();
    textures_.clear();
}

} // namespace nexus
