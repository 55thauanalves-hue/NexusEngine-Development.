# NEXUS ENGINE 1.5.0 — Changelog

## O que foi implementado e verificado (Headless C++17)
- **Personagem humanoide 3D (`Mesh::createHumanoid`)**:
  - Adicionado em `engine/include/nexus/render/mesh.hpp` e `engine/src/mesh.cpp` (555 vértices, 704 triângulos: cabeça, pescoço, tronco, pelve, ombros, braços, mãos, pernas e botas).
  - Substituiu o bloco cyan em `AIEditorBridge` (`engine/src/ai_editor_bridge.cpp`), `SoftwarePreview` (`engine/src/software_preview.cpp`) e nas cenas salvas.
- **Casa abandonada aprimorada (`Mesh::createHouse`)**:
  - Agora inclui varanda frontal coberta com pilares, batente da porta e chaminé de pedra (133 vértices, 84 triângulos).
- **Cena inicial de DARK FOREST (`assets/scenes/santa_bruma.nxscene`)**:
  - Gerada em `examples/physics_demo.cpp` com 37 entidades (terreno, casa abandonada, floresta de pinheiros ao redor, pedras com colisão, vegetação baixa, iluminação noturna, neblina e personagem humanoide jogável).
  - `assets/scenes/abandoned_night.nxscene` atualizada para usar o personagem humanoide.
- **Editor Desktop e CMake**:
  - `apps/nexus_editor_app.cpp` carrega automaticamente `assets/scenes/santa_bruma.nxscene` (com fallback procedural se ausente) e atualiza o título para `NEXUS ENGINE 1.5 Editor - Santa Bruma (DARK FOREST)`.
  - `CMakeLists.txt` e `android/CMakeLists.android.txt` atualizados para `VERSION 1.5.0`.
  - `CMakeLists.txt` agora adiciona `third_party` e `third_party/tinygltf` aos diretórios de include quando presentes.
- **Testes (`tests/nexus_tests.cpp`)**:
  - Todos os 68 testes anteriores preservados + 3 novos testes = **71 passed, 0 failed**.

## Limitações honestas deste ambiente offline
- **Sem compilação gráfica real (SDL2 + Dear ImGui + Vulkan)** neste sandbox: faltam internet, `cmake`, `libsdl2-dev`, `libvulkan-dev`, `glslang-tools`, `Dear ImGui`, `tinygltf`, `stb_image.h` e Android SDK/NDK.
- **Sem screenshot da janela real do editor**: `nexus_15_preview.png` é uma renderização do **rasterizador por software** da cena `santa_bruma.nxscene`.
- **Sem APK Android ARM64 compilado ou testado**.
- Para compilar e executar o editor gráfico real com Lavapipe/GPU, utilize `.github/workflows/ci.yml` (GitHub Actions) ou siga `docs/SETUP_DESKTOP_GUI.md` em um ambiente Linux com internet.
