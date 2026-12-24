# Relatório de Evolução — NEXUS ENGINE 1.2 → 1.3

## O que foi implementado, compilado e testado em software (C++17, 0 warnings)
- **Seleção real de objetos no viewport 3D (`editor/viewport_picker.*` + `editor/editor_shell.*`):**
  - Implementados `ViewportPicker::screenToRay(...)`, `rayIntersectsSphere(...)` e `pickEntity(...)` (retornando a entidade mais próxima atingida pelo raio 3D da câmera).
  - Integrado `EditorShell::selectAtViewportPixel(px, py, width, height)` para seleção direta por clique na viewport.
- **Ponto de entrada real do editor desktop (`apps/nexus_editor_app.cpp`):**
  - Código real SDL2 + Vulkan + Dear ImGui protegido por `#ifdef NEXUS_ENABLE_DESKTOP_GUI`, conectando Toolbar (`Play`/`Pause`/`Stop`), Hierarquia, Inspetor (`DragFloat3`), Explorador de Recursos, Console, Painel da `NEXUS AI` e clique no viewport via `selectAtViewportPixel`.
  - **Não compilado neste sandbox** por falta de `SDL2`, `Vulkan SDK`, `glslangValidator` e `Dear ImGui`.
- **Guia gratuito de instalação (`docs/SETUP_DESKTOP_GUI.md`):**
  - Passos completos em Ubuntu/Debian para instalar gratuitamente `libsdl2-dev`, `libvulkan-dev`, `glslang-tools`, `mesa-vulkan-drivers`, `Dear ImGui` (MIT), `tinygltf` (MIT) e `stb_image.h` (MIT/Public Domain), compilar shaders SPIR-V e rodar o editor gráfico.
- **Build & Android:** `CMakeLists.txt` (`1.3.0`, nova opção `NEXUS_ENABLE_DESKTOP_GUI`), `Makefile` e `android/CMakeLists.android.txt` (`1.3.0`).

## Separação honesta de validação
- **Validado neste sandbox (Headless C++17, `g++ 12.2.0`):** compilação com 0 erros/alertas, todos os 63 testes da 1.2 preservados + novos testes de ray picking e seleção na viewport.
- **NÃO validado neste sandbox (faltam SDKs e hardware):**
  - Compilação/execução de `nexus_editor_app` com `NEXUS_ENABLE_DESKTOP_GUI=ON` (SDL2 + Vulkan + Dear ImGui).
  - Shaders SPIR-V compilados (`glslangValidator`).
  - Decodificação PNG/JPEG (`stb_image.h`) e `tinygltf`.
  - APK Android ARM64 e teste em aparelho físico (sem Android SDK/NDK).
