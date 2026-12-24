# Relatório de Evolução — NEXUS ENGINE 0.3 → 0.4

## O que foi implementado e validado com testes
- **Núcleo (`core/`):**
  - `Logger` estruturado (`Debug`, `Info`, `Warn`, `Error`) com timestamp ISO e buffer circular.
  - `EventBus` desacoplado (`EntityCreated`, `EntityDestroyed`, `Collision`, `TriggerEnter`, `SceneLoaded`, `SceneSaved`).
  - `ResourceManager` com cache de malhas/texturas (`Texture2D::createCheckerboard`, `createSolid`) e estimativa de uso de memória.
  - `Profiler` de frame CPU (ms, FPS, draw calls, visíveis vs. culled, triângulos estimados).
- **Física (`physics.cpp`, `entity.hpp`):**
  - Colisões **Capsule-vs-Box**, **Capsule-vs-Sphere** e **Capsule-vs-Capsule** reais (além de Box/Sphere da 0.3).
  - **Broadphase** com bounding sphere antes da narrowphase.
  - **Triggers** (`isTrigger = true`) disparando `EventType::TriggerEnter` no `EventBus` sem separação física.
- **Câmera, Culling, LOD & Qualidade (`culling.hpp`, `lighting.hpp`):**
  - **Frustum Culling** real com 6 planos extraídos da matriz view-projection (depth 0..1 Vulkan).
  - Seletor **LOD** (`0`, `1`, `2`) escalado pelo perfil de qualidade.
  - Adicionado preset **`QualityPreset::Ultra`** (`msaaSamples = 8`).
- **NEXUS AI (`nexus_ai.*`, `local_http.*`):**
  - Pilha real de **Undo** (`undoLastSceneChange`) com snapshots completos `.nxscene` antes de cada alteração.
  - Cliente **HTTP POSIX real** (`localHttpPostJson`) para conectar a um servidor **Ollama** local (`127.0.0.1:11434/api/generate`), sem dependências pagas e com fallback limpo quando offline.
- **Android (`android/CMakeLists.android.txt`):** atualizado para incluir **todos** os novos arquivos `.cpp` da 0.4.

## Estruturado (aguardando SDK/NDK externo para compilar e testar)
- **`VulkanRenderer` (`vulkan_renderer.cpp`):** expandido com criação de `VkSurfaceKHR` (`ANativeWindow` no Android), `VkSwapchainKHR`, `VkImageView`s, depth buffer (`VkImage`/`VkDeviceMemory`/`VkImageView`), `VkRenderPass`, `VkFramebuffer`s, `VkSemaphore`/`VkFence`, `drawFrame` com `vkQueuePresentKHR` e recriação no `resize()`. **Não foi compilado nem validado em GPU real** neste ambiente porque os headers `vulkan/vulkan.h` (Vulkan SDK) não estão instalados.
- **APK Android:** não gerado nem testado em aparelho (Android NDK não instalado neste ambiente).
- **Ainda pendente para 0.5:** pipeline gráfico completo dentro do `VulkanRenderer` (buffers de vértice/índice/uniform e binding de descritores), carregador **glTF 2.0** (com skinning esquelético), **Editor visual gráfico** (Dear ImGui sobre Vulkan) e cliente HTTP WinSock2 para Windows.
