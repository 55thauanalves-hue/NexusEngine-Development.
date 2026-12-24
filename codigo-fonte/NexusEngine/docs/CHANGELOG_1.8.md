# NEXUS ENGINE 1.8.0 — Auditoria Real de Vulkan e Shaders

## Bugs reais encontrados e corrigidos na auditoria estática
1. **`shaders/pbr_basic.vert` × `shaders/pbr_basic.frag` (`CameraUBO` incompatível):**
   - `pbr_basic.vert` declarava apenas `view`, `proj`, `cameraPos`, `_pad0`, `sunDirection`, `_pad1`.
   - `pbr_basic.frag` declarava `fogDensity`, `sunIntensity`, `sunColor`, `pointLightCount`, `fogColor` e `pointLights[4]`.
   - Corrigido: `pbr_basic.vert` agora usa a mesma definição exata de `CameraUBO` e `PointLightData`.
2. **`engine/src/vulkan_renderer.cpp` (`VK_MAKE_VERSION`):**
   - Atualizado de `0.4.0` para `1.8.0`.

## Bug crítico encontrado e documentado (exige SDK Vulkan/SDL2 para implementar e testar)
- **`VulkanRenderer::initialize()` (`engine/src/vulkan_renderer.cpp:253`):**
  - Cria `VkSurfaceKHR` apenas dentro de `#ifdef __ANDROID__`. No desktop (`SDL2`), `nativeSurface` é ignorado (`(void)nativeSurface;`) e `swapchain` permanece `VK_NULL_HANDLE`, fazendo `drawFrame()` retornar sem desenhar malhas na janela.
  - Também ainda falta criar o pipeline gráfico real, vertex/index buffers, descriptor sets e submeter `vkCmdDrawIndexed` dentro de `drawFrame()`.

## Bloqueios do ambiente offline
- Sem internet, sem conta/token GitHub para acionar GitHub Actions automaticamente, e sem `cmake`, `libsdl2-dev`, `libvulkan-dev`, `glslang-tools`, `Dear ImGui`, `tinygltf`, `stb_image.h`, `miniaudio.h` ou Android NDK neste sandbox.
- Nenhuma etapa gráfica, de áudio físico ou Android foi marcada como concluída sem evidência real.
