# NEXUS ENGINE 1.7.0 — Changelog

## O que foi implementado e verificado (Headless C++17)
- **Áudio ambiente real em WAV PCM 16-bit (`WavWriter`)**:
  - Criado `engine/include/nexus/audio/wav_writer.hpp` (zero dependências externas).
  - Gerados `assets/audio/wind_forest.wav` e `assets/audio/crickets_night.wav` com cabeçalho `RIFF/WAVE` válido e prontos para reprodução via `miniaudio`.
  - Adicionados `AudioEngine::queuedEvents()` e `AudioEngine::isMiniaudioCompiled()`.
  - Adicionada opção `NEXUS_ENABLE_MINIAUDIO` em `CMakeLists.txt` e download gratuito de `miniaudio.h` em `.github/workflows/ci.yml`.
- **Editor Desktop (`apps/nexus_editor_app.cpp`)**:
  - Título atualizado para `NEXUS ENGINE 1.7 Editor - Santa Bruma (DARK FOREST)`.
  - Adicionados botões **Load Santa Bruma** e **Reset Camera** na Toolbar, além de exibição de `tag`, `meshName` e seletor `Albedo` (`ColorEdit3`) no Inspector.
- **Diagnóstico de ambiente (`tools/check_env.sh`)**:
  - Script gratuito para verificar `g++`, `cmake`, `ninja`, `glslangValidator`, `vulkaninfo`, headers de `SDL2`/`Vulkan`/`ImGui`/`tinygltf`/`stb_image.h`/`miniaudio.h` e `ANDROID_NDK`.
- **Testes (`tests/nexus_tests.cpp`)**:
  - Todos os 74 testes anteriores preservados + 3 novos testes = **77 passed, 0 failed**.

## Limitações honestas deste ambiente offline
- **Sem compilação gráfica real (SDL2 + Dear ImGui + Vulkan)**, **sem execução com Lavapipe/GPU**, **sem reprodução física via `miniaudio`**, **sem screenshot real da janela do editor** e **sem APK Android ARM64**.
- Rode `bash tools/check_env.sh` ou `.github/workflows/ci.yml` em um ambiente Linux com internet para validar esses itens.
