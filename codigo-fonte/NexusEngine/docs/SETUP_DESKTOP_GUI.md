# Guia Gratuito de Instalação — Editor Desktop (SDL2 + Vulkan + Dear ImGui)

O sandbox onde os testes headless da Nexus Engine foram executados **não possui** headers gráficos (`SDL2`, `Vulkan SDK`, `Dear ImGui`), compilador SPIR-V (`glslangValidator`), `tinygltf`, `stb_image` nem Android NDK.

Abaixo está o caminho **100% gratuito e open-source** para compilar e abrir o editor gráfico real (`apps/nexus_editor_app.cpp`) no seu computador ou no GitHub Actions.

## 1. Ubuntu / Debian Linux
```bash
sudo apt update
sudo apt install -y build-essential cmake git \
    libsdl2-dev libvulkan-dev vulkan-tools glslang-tools mesa-vulkan-drivers
```

## 2. Bibliotecas header-only gratuitas (pasta `third_party/`)
```bash
mkdir -p third_party
git clone --depth 1 https://github.com/ocornut/imgui.git third_party/imgui
git clone --depth 1 https://github.com/syoyo/tinygltf.git third_party/tinygltf
curl -L https://raw.githubusercontent.com/nothings/stb/master/stb_image.h -o third_party/stb_image.h
```
Licenças:
- **Dear ImGui:** MIT
- **SDL2:** zlib
- **Vulkan SDK / Lavapipe:** Apache 2.0 / MIT
- **tinygltf:** MIT
- **stb_image.h:** MIT / Public Domain

## 3. Compilar shaders SPIR-V
```bash
glslangValidator -V shaders/pbr_basic.vert -o shaders/pbr_basic.vert.spv
glslangValidator -V shaders/pbr_basic.frag -o shaders/pbr_basic.frag.spv
```

## 4. Compilar com CMake
```bash
cmake -S . -B build -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_ENABLE_DESKTOP_GUI=ON
cmake --build build -j
./build/nexus_editor_app
```
(No primeiro build visual com GPU, conecte o draw data do ImGui ao command buffer em `VulkanRenderer::drawFrame` usando `imgui_impl_vulkan.cpp`.)

## 5. Android NDK ARM64 (gratuito)
Instale o Android SDK Command-Line Tools + NDK r26+ e compile `android/CMakeLists.android.txt` para `arm64-v8a` (ou use o workflow `.github/workflows/ci.yml`).
