# Relatório de Evolução — NEXUS ENGINE 1.1 → 1.2

## O que foi implementado, compilado e testado (C++17, 0 warnings)
- **Explorador de recursos real (`editor/editor_shell.*`):**
  - Adicionado `AssetBrowserEntry` e `EditorShell::refreshAssetBrowser(rootDir)` usando `std::filesystem::recursive_directory_iterator` para listar arquivos reais do projeto (`Model`, `Texture`, `Scene`, `Shader`, `Other`) com tamanho em bytes.
- **Frustum culling + métricas de desempenho (`render/software_preview.*`):**
  - Integrado `Frustum::fromViewProjection(viewProj)` dentro de `SoftwarePreview::renderScene(...)`, respeitando `RenderSettings::enableFrustumCulling`.
  - Adicionado `RenderStats` (`totalEntities`, `renderedEntities`, `culledEntities`, `trianglesDrawn`) via `lastStats()`.
- **`NEXUS AI` em português — regras locais offline (`ai/ai_editor_bridge.*`):**
  - Adicionado `isExternalModelConnected()` retornando `false` explicitamente (sem fingir LLM conectado).
  - Suporte aos comandos solicitados: `"Crie uma casa abandonada."`, `"Coloque árvores ao redor do terreno."`, `"Adicione uma iluminação noturna."`, `"Crie um personagem jogável."`, `"Adicione colisão nas pedras."` e `"Melhore a iluminação da cena."`.
- **Build & Android:** `CMakeLists.txt`, `Makefile` e `android/CMakeLists.android.txt` atualizados para `1.2.0`.

## Separação honesta de validação
- **Validado neste sandbox (Headless C++17, `g++ 12.2.0`):** compilação com 0 erros/alertas, todos os 59 testes da 1.1 preservados + novos testes de AssetBrowser, frustum culling e comandos da IA.
- **NÃO validado neste sandbox (exige SDKs/bibliotecas externas e hardware):**
  - Janela gráfica **Dear ImGui + SDL2 + Vulkan** (sem `imgui.h`, `vulkan/vulkan.h`, `SDL2/SDL.h` ou `glslangValidator`).
  - Decodificação PNG/JPEG (`stb_image.h`) e `tinygltf`.
  - APK Android ARM64 e teste em aparelho físico (sem Android SDK/NDK).
