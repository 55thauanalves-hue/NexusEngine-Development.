# Relatório de Evolução — NEXUS ENGINE 1.3 → 1.4

## O que foi implementado, compilado e testado neste sandbox (C++17, 0 warnings)
- **Câmera orbit/zoom do editor (`render/camera.*` + `editor/editor_shell.*`):**
  - Adicionados `Camera::orbitAround(...)`, `Camera::zoom(...)`, `EditorShell::orbitViewportCamera(...)` e `EditorShell::zoomViewportCamera(...)`.
  - Ligados em `apps/nexus_editor_app.cpp` ao arraste com botão direito do mouse (`SDL_BUTTON_RIGHT`) e roda do mouse (`SDL_MOUSEWHEEL`).
- **Cena de demonstração salva em disco (`assets/scenes/abandoned_night.nxscene`):**
  - Gerada com terreno, casa abandonada, árvores ao redor, pedras com colisão, vegetação, iluminação noturna e personagem jogável.
- **GitHub Actions CI (`.github/workflows/ci.yml`):**
  - Job `desktop-and-vulkan` atualizado para instalar gratuitamente `libsdl2-dev`, `libvulkan-dev`, `glslang-tools`, `mesa-vulkan-drivers`, clonar `ocornut/imgui`, `syoyo/tinygltf` e `stb_image.h`, compilar shaders SPIR-V e compilar `nexus_editor_app` com `-DNEXUS_ENABLE_VULKAN=ON -DNEXUS_ENABLE_DESKTOP_GUI=ON`, publicando o binário como artefato.
- **Verificação de compilação headless de `apps/nexus_editor_app.cpp`:** validada sem erros/alertas.

## O que NÃO foi compilado nem executado neste sandbox offline
- **Instalação de SDL2 / Vulkan SDK / Dear ImGui / `tinygltf` / `stb_image`:** bloqueada porque este sandbox não possui acesso à internet nem os pacotes de desenvolvimento pré-instalados.
- **Janela gráfica real aberta / renderização GPU Vulkan:** não executadas neste servidor headless (exigem ambiente com SDL2/Vulkan ou runner Linux desktop/GitHub Actions).
- **APK Android ARM64:** Android SDK/NDK não está instalado neste ambiente.
