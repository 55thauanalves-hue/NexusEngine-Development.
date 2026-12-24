# NEXUS ENGINE 1.9.0 — Pipeline Vulkan Desktop Completo (código)

## Implementado em `engine/include/nexus/render/vulkan_renderer.hpp`, `engine/src/vulkan_renderer.cpp` e `apps/nexus_editor_app.cpp`
- **Superfície desktop desacoplada (`SDL_Vulkan_CreateSurface`):** `VulkanConfig` recebeu `requiredInstanceExtensions` e `createSurfaceFn`, mantendo `nexus_core` livre de dependência SDL2 (compatível com Android NDK). `apps/nexus_editor_app.cpp` agora consulta `SDL_Vulkan_GetInstanceExtensions` e cria a `VkSurfaceKHR` real.
- **Estruturas GPU verificadas em compile-time:** `PointLightGPU` (32 B), `CameraUBO` (320 B) e `DrawPushConstants` (96 B) com `static_assert` garantindo alinhamento `std140` idêntico a `shaders/pbr_basic.vert` e `shaders/pbr_basic.frag`.
- **Descritores e Uniform Buffer:** criados `VkDescriptorSetLayout`, `VkDescriptorPool`, `VkDescriptorSet` e buffer `CameraUBO` mapeado para atualização por frame.
- **Pipeline gráfico Vulkan:** `createGraphicsPipeline()` com `vertModule`/`fragModule`, layout de vértice `Vertex` (`position`, `normal`, `u/v`), depth test/write, viewport/scissor dinâmicos e `DrawPushConstants`.
- **Upload de malhas GPU (`uploadMesh`) + `vkCmdDrawIndexed`:** pré-carregamento de `cube`, `sphere`, `tree`, `rock`, `house`, `humanoid` e upload de `terrain` a partir do editor, desenhando cada entidade ativa da cena `santa_bruma.nxscene` com `vkCmdDrawIndexed`.

## O que foi vs. o que NÃO foi validado neste ambiente
- **Validado localmente (`g++ 12.2.0` offline):** `make clean && make test` (**`79 passed, 0 failed`**, 0 erros, 0 avisos) + `static_assert`s de layout GPU.
- **NÃO validado neste ambiente offline:** o caminho `#ifdef NEXUS_ENABLE_VULKAN` e `#ifdef NEXUS_ENABLE_DESKTOP_GUI` **ainda não foi compilado nem executado** aqui porque o sandbox não tem internet, `cmake`, `libsdl2-dev`, `libvulkan-dev`, `glslang-tools`, `Dear ImGui`, `Lavapipe` ou `Xvfb`. Nenhuma captura ou evidência de frame Vulkan pôde ser gerada neste ambiente.
