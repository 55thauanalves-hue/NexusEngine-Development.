# Relatório de Evolução — NEXUS ENGINE 0.6 → 0.7

## O que foi implementado e verificado (0 warnings)
- **Decodificador binário GLB v2 real (`render/gltf_loader.*`):**
  - Implementadas `decodeGlbMeshBytes` e `loadGlbMeshFile` (zero dependências externas).
  - Decodifica `bufferViews`, `accessors` (`POSITION` VEC3 float, `NORMAL` VEC3 float, `TEXCOORD_0` VEC2 float, `indices` `u8`/`u16`/`u32`) e fatores PBR `pbrMetallicRoughness` (`baseColorFactor`, `metallicFactor`, `roughnessFactor`) diretamente do chunk `BIN\0`.
  - Validação estrita contra arquivos truncados, cabeçalho inválido e accessors fora dos limites.
- **Modelo 3D real de teste (`assets/models/nexus_cube.glb`, licença CC0):**
  - 1.808 bytes, 24 vértices, normais de face, UVs, 36 índices (`uint16`), material metálico azul (`metallic=0.75`, `roughness=0.28`).
- **Integração com `ResourceManager` (`core/resource_manager.*`):**
  - Adicionados `loadGLB(key, path)`, `registerMaterial`, `getMaterial` e contabilização de memória dos modelos e materiais importados.
- **Demo 0.7 (`examples/physics_demo.cpp`):**
  - Carrega `assets/models/nexus_cube.glb` pelo `ResourceManager` e renderiza a malha real importada com seu material PBR metálico sobre o terreno 3D.

## Limitações reais (ainda não validadas neste servidor headless)
- **Vulkan GPU / janela SDL2:** `vulkan/vulkan.h` e `SDL2/SDL.h` não estão instalados neste sandbox; o `VulkanRenderer` não foi compilado nem validado em GPU real aqui.
- **APK Android ARM64:** Android SDK/NDK não está instalado neste ambiente.
- **Skinning esquelético / texturas embutidas no GLB / animações binárias:** ainda pendentes; o decodificador atual cobre geometria (`POSITION`/`NORMAL`/`TEXCOORD_0`/`indices`) e fatores PBR do material.
