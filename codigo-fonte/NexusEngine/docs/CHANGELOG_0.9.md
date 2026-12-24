# Relatório de Evolução — NEXUS ENGINE 0.8 → 0.9

## O que foi implementado, compilado e testado em software (C++17, 0 warnings)
- **Decodificação real de texturas (`render/image_loader.*` + `core/resource_manager.*`):**
  - Implementados `decodePPMBytes` (P6 RGB → RGBA8), `decodeBMPBytes` (BMP 24/32-bit sem compressão, bottom-up e top-down → RGBA8) e `loadTextureFile` (zero dependências).
  - Integrado `ResourceManager::loadTexture(key, path)` com cache e contabilização de memória.
  - Adicionada textura gratuita CC0: `assets/textures/checker_stone.ppm` (64×64).
  - Nota: decodificação PNG/JPEG requer `stb_image.h` (MIT/Public Domain), não baixável neste sandbox offline.
- **Animação esquelética (`animation/skeleton_animator.*`):**
  - Implementado `SkeletonAnimator` com `BoneTransform`, `BoneTrack`, `AnimationClip` e interpolação linear de keyframes.
  - Clips embutidos: `Idle`, `Walk`, `Run` e `Jump` (`leftLeg`, `rightLeg`, `leftArm`, `rightArm`, `spine`).
  - Sincronização direta com `CharacterController::animState()` via `updateFromCharacter`.
- **Editor visual (`editor/editor_state.*`):**
  - Adicionados `GizmoMode` (`Translate`, `Rotate`, `Scale`), `applyGizmoDelta`, `setSelectedRotation` e pilha limitada de `Undo` / `Redo` (snapshots `.nxscene`, até 32 passos).
- **Integração NEXUS AI + EditorState (`ai/ai_editor_bridge.*`):**
  - `AIEditorBridge` conecta `NexusAI` ao `EditorState` com verificação explícita de permissões (`EditCode`, `CreateFiles`), bloqueio de exclusão sem confirmação do usuário, snapshots automáticos de undo, log de auditoria e diagnóstico de cena (`diagnoseScene()`). Zero APIs pagas.
- **Android ARM64 (`android/CMakeLists.android.txt`):**
  - Atualizado para `0.9.0` incluindo `image_loader.cpp`, `skeleton_animator.cpp` e `ai_editor_bridge.cpp`.

## Separação honesta de validação
- **Headless / Software (`g++ 12.2.0`, `-std=c++17 -O2 -Wall -Wextra -Wpedantic`):** compilado com 0 erros/alertas e todos os testes executados e aprovados.
- **Vulkan por software (Lavapipe) / GPU real:** não validado neste sandbox (sem headers `vulkan/vulkan.h`, `SDL2/SDL.h` ou `glslangValidator`).
- **Android físico / APK:** não compilado nem testado neste ambiente (sem Android SDK/NDK).
- **Dear ImGui / `tinygltf` / `stb_image`:** integração visual/bibliotecas externas pendentes para ambiente com acesso às dependências.
