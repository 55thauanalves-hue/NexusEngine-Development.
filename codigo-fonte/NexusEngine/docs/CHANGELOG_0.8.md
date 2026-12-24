# Relatório de Evolução — NEXUS ENGINE 0.7 → 0.8

## O que foi implementado, compilado e testado em software (C++17, 0 warnings)
- **Importação glTF 2.0 expandida (`render/gltf_loader.*` + `core/resource_manager.*`):**
  - Refatorado decodificador compartilhado `decodeGltfJsonAndBin(...)` para GLB v2 e `.gltf` + `.bin` externos.
  - Adicionado `loadGltfMeshFile(...)` resolvendo o URI de buffer externo relativo ao diretório do `.gltf`.
  - Adicionada extração de metadados e bytes de imagens embutidas (`EmbeddedImageInfo` via `images[]` + `bufferView`).
  - Adicionado `ResourceManager::loadGltfModel(key, path)` (auto-dispatch `.glb`/`.gltf` com cache por chave).
  - Novo modelo gratuito CC0 de demonstração: `assets/models/nexus_pillar.gltf` + `assets/models/nexus_pillar.bin` (840 bytes, 24 vértices, 36 índices, material pedra).
  - Avaliação `tinygltf`: biblioteca header-only sob licença MIT (gratuita e compatível), recomendada como próximo passo para suportar skins esqueléticos, múltiplas primitivas e decodificação PNG/JPEG (`stb_image`).
- **Mundo 3D jogável (`render/world_builder.*` + `examples/physics_demo.cpp`):**
  - Adicionado `WorldBuilder::scatterVegetation(...)` (arbustos/vegetação atravessáveis ajustados ao terreno).
  - Demo 0.8 integra terreno, árvores, pedras, vegetação, casa, iluminação, sombras, neblina e os dois modelos importados (`nexus_cube.glb` e `nexus_pillar.gltf`) via `ResourceManager`.
- **Personagem 3D + Câmera 1ª/3ª pessoa:**
  - `CharacterController` + `Camera::updateFollow` verificados com caminhada, corrida (`runHeld`), salto, gravidade e alternância `FirstPerson` / `ThirdPerson`.
- **Estrutura de Editor Multiplataforma (`editor/editor_state.*`):**
  - Adicionada classe `EditorState` desacoplada de UI (pronta para Dear ImGui/Vulkan): hierarquia de objetos, seleção, criação/remoção, inspetor (posição, escala, material), modo de câmera da viewport e salvamento/carregamento de cena (`.nxscene`).
- **Controles por toque para Android (`platform/touch_controls.*`):**
  - Adicionada classe `TouchControls` com joystick virtual esquerdo (deadzone + clamp circular), arraste direito para câmera, botões de salto/corrida e conversão direta para `CharacterInput`.
  - Incluído em `android/CMakeLists.android.txt` (versão `0.8.0`).

## Separação honesta de validação
- **Implementado, compilado e testado em software (`g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic`):** núcleo C++17, física, personagem, câmera 1ª/3ª pessoa, decodificador GLB/`.gltf`+`.bin`/imagens embutidas, `ResourceManager`, `WorldBuilder`, `EditorState`, `TouchControls` e `SoftwarePreview` (CPU).
- **NÃO validado em GPU / dispositivo físico neste sandbox:**
  - Backend Vulkan real (`NEXUS_ENABLE_VULKAN=ON`): headers `vulkan/vulkan.h`, `SDL2/SDL.h` e `glslangValidator`/`glslc` não estão instalados neste ambiente.
  - APK Android ARM64: Android SDK/NDK não está instalado neste ambiente; nenhum APK foi compilado ou instalado em aparelho físico.
  - Dear ImGui & `miniaudio`: integração visual/áudio de hardware permanece pendente.
