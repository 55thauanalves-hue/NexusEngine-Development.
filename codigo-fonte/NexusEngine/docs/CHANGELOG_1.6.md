# NEXUS ENGINE 1.6.0 — Changelog

## O que foi implementado e verificado (Headless C++17)
- **Transição suave entre animações (`SkeletonAnimator::crossfadeTo`)**:
  - Adicionados `crossfadeTo(name, durationSeconds, resetTime)`, `isTransitioning()`, `blendWeight()` e `previousClipName()` em `engine/include/nexus/animation/skeleton_animator.hpp` e `engine/src/skeleton_animator.cpp`.
  - `updateFromCharacter` agora dispara crossfade automático (`0.18s`) ao trocar entre `Idle`, `Walk`, `Run`, `Jump` e `Fall`.
  - `currentPose()` interpola todos os ossos entre o clipe anterior e o clipe de destino.
- **Cena `assets/scenes/santa_bruma.nxscene` aprimorada (38 entidades)**:
  - Adicionado marcador emissivo de lanterna na varanda (`PorchLantern_SantaBruma`) e luz pontual quente (`{1.0f, 0.72f, 0.32f}`, intensidade `11.0`, alcance `16.0`).
  - Integrado enfileiramento de som ambiente em loop via `AudioEngine` (`wind_forest.ogg`, `crickets_night.ogg`) — apenas interface lógica, sem backend físico de áudio linkado.
- **Versão e CMake**:
  - `CMakeLists.txt`, `android/CMakeLists.android.txt` e `apps/nexus_editor_app.cpp` atualizados para `1.6.0`.
- **Testes (`tests/nexus_tests.cpp`)**:
  - Todos os 71 testes anteriores preservados + 3 novos testes = **74 passed, 0 failed**.

## Limitações honestas deste ambiente offline
- **Sem compilação gráfica real (SDL2 + Dear ImGui + Vulkan)**, **sem execução com Lavapipe/GPU**, **sem `tinygltf`/`stb_image.h`**, **sem screenshot real da janela do editor** e **sem APK Android ARM64**, pois o sandbox não possui internet nem os SDKs/headers necessários.
- `nexus_16_preview.png` é uma captura do **rasterizador por software** da cena `santa_bruma.nxscene` (não comprova renderização Vulkan).
