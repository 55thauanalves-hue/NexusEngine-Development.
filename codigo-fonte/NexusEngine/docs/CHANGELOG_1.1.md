# Relatório de Evolução — NEXUS ENGINE 1.0 → 1.1

## O que foi implementado, compilado e testado (C++17, 0 warnings)
- **`EditorShell` (`editor/editor_shell.*`):** núcleo unificado de editor pronto para binding com Dear ImGui, integrando:
  - **Viewport 3D:** `renderViewportPPM(path, w, h)` com câmera, iluminação, sombras e neblina.
  - **Hierarquia & Inspetor:** conectados ao `EditorState` (seleção, gizmos `Translate`/`Rotate`/`Scale`, Undo/Redo).
  - **Console:** log estruturado (`INFO`/`WARN`/`ERROR`) via `consoleLog()`.
  - **Painel da `NEXUS AI`:** `sendAIChat(prompt)` aceita comandos em português, registra histórico de conversa (`chatHistory()`), bloqueia alterações enquanto a simulação está rodando e oferece `undoFromAI()`.
  - **Execução (`Play` / `Pause` / `Stop`):** salva snapshot exato do estado de edição ao pressionar `play()`, congela física ao pressionar `pause()`, e restaura exatamente a cena original ao pressionar `stop()`.
- **Build & Android:** `CMakeLists.txt`, `Makefile` e `android/CMakeLists.android.txt` atualizados para `1.1.0` com `editor_shell.cpp`.

## Separação honesta de validação
- **Validado neste sandbox (Headless C++17, `g++ 12.2.0`):** compilação com 0 erros/alertas, testes automatizados preservando todos os 53 testes da 1.0 + novos testes do `EditorShell`.
- **NÃO validado neste sandbox (requer SDKs/bibliotecas externas e hardware):**
  - Janela gráfica **Dear ImGui + SDL2 + Vulkan** (sem `imgui.h`, `vulkan/vulkan.h`, `SDL2/SDL.h` ou `glslangValidator`).
  - Decodificação PNG/JPEG (`stb_image.h`) e `tinygltf`.
  - APK Android ARM64 e teste em aparelho físico (sem Android SDK/NDK).
