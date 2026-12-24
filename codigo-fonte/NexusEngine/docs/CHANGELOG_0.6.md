# Relatório de Evolução — NEXUS ENGINE 0.5 → 0.6

## O que foi implementado e verificado nesta entrega
- **GLB v2 Binary Parser (`render/gltf_loader.*`):** adicionado suporte real a leitura de arquivos binários `.glb` (`parseGlbBytes` e `loadGlbFile`), validando `magic = "glTF"`, `version = 2`, chunks `JSON` e `BIN\0`, preservando os metadados e carregando os bytes brutos do payload binário em `binBuffer`. Testado com GLB v2 válido e truncado/inválido.
- **GitHub Actions CI (`.github/workflows/ci.yml`):** workflow completo pronto para rodar automaticamente em qualquer repositório GitHub com:
  1. Validação dos shaders GLSL (`shaders/pbr_basic.vert/.frag`) -> SPIR-V via `glslangValidator`.
  2. Build headless + `ctest`.
  3. Build com `-DNEXUS_ENABLE_VULKAN=ON` + teste via **Lavapipe** (Vulkan software ICD).
  4. Build **Android NDK r26 (`arm64-v8a`)** gerando `libnexus_android.so` e publicando como artefato.
- **Documentação de dependências gratuitas (`docs/DEPENDENCIES.md`):** mapeamento MIT/zlib/Apache 2.0 (`Vulkan SDK`, `SDL2`, `tinygltf`, `Dear ImGui`, `miniaudio`, `Android NDK`).
- **Todos os testes da 0.5 preservados** (`TriggerEnter`/`Stay`/`Exit`, pilha de 3 caixas, anti-tunneling, Capsule, glTF JSON, AudioEngine, EngineConfig, Frustum, Undo da IA).

## Limitações reais (ainda não validadas neste servidor headless)
- **Vulkan GPU / janela SDL2:** headers `vulkan/vulkan.h` e `SDL2/SDL.h` não estão instalados neste sandbox. O workflow GitHub Actions está pronto para compilar e testar assim que o projeto for enviado ao GitHub.
- **APK Android ARM64:** Android SDK/NDK não está instalado neste sandbox; nenhum APK foi gerado ou instalado em aparelho físico.
- **Decodificação completa de accessors glTF -> `Vertex` + skinning GPU:** recomenda-se integrar `tinygltf` (MIT) para evitar reescrever toda a especificação binária do zero.
- **Dear ImGui & miniaudio:** ainda pendentes de integração visual/hardware; `EditorCLI` e `AudioEngine` (interface + atenuação espacial) seguem ativos.
