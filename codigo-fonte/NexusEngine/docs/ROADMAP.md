# Roadmap — NEXUS ENGINE + NEXUS AI

## Milestone 0.1 — núcleo inicial (concluído)
- [x] Projeto CMake e biblioteca C++17
- [x] Vetor 3D e transformação básica
- [x] Entidades, cena e física AABB inicial

## Milestone 0.2 — fundação corrigida + 3D + IA local (esta entrega)
- [x] Correção dos bugs de física da 0.1 (`grounded` invertido, ordem chão/pares, `scale`, `\\n`)
- [x] Matemática 3D (`Vec3`, `Mat4`, `Quat`), `Camera`, `Mesh` (procedural + `.obj`), `Terrain` heightfield
- [x] Física fixed-timestep, solver iterativo, atrito, colisão com terreno e raycast
- [x] `SoftwarePreview` CPU z-buffer para validação visual headless
- [x] `NexusAI` local com permissões controladas e histórico de auditoria
- [x] `EditorCLI` headless e persistência `.nxscene`
- [x] Suíte de testes automatizados (`tests/nexus_tests.cpp`)
- [x] Estrutura inicial `VulkanRenderer` + shaders GLSL 450 PBR (pendente validação com Vulkan SDK)
- [x] Template inicial `android/` para NativeActivity (pendente NDK)

## Milestone 0.3 — Vulkan completo em janela real
- [ ] Swapchain, image views, depth buffer, render pass e pipeline gráfico completo
- [ ] Integração de janela desktop (SDL2/GLFW) e superfície Android (`ANativeWindow`)
- [ ] Compilação de shaders GLSL -> SPIR-V no build (`glslc`)
- [ ] Carregamento de texturas e modelos glTF

## Milestone 0.4 — editor visual e física avançada
- [ ] Interface gráfica do editor (Dear ImGui sobre Vulkan)
- [ ] Viewport 3D interativa com seleção via raycast
- [ ] Corpos rígidos com rotação, veículos e animação esquelética

## Milestone 0.5 — Android NDK e exportação APK
- [ ] Build real com Android NDK e empacotamento APK
- [ ] Entrada por toque, otimização de memória/GPU mobile e testes em aparelho real
