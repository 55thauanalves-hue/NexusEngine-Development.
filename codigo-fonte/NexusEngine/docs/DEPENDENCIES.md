# Dependências Recomendadas (100% Gratuitas e Open-Source)

A **NEXUS ENGINE 0.6** compila seu núcleo (`nexus_core`), física, IA local, editor CLI, `SoftwarePreview` e testes automatizados com **zero dependências externas obrigatórias** além de um compilador C++17.

Para os módulos de plataforma/produção, recomenda-se adicionar via `CMake FetchContent` ou gerenciador de pacotes local:

| Biblioteca | Licença | Finalidade |
| :--- | :--- | :--- |
| **Vulkan SDK** (`vulkan/vulkan.h`, `glslangValidator`) | Apache 2.0 | Renderização 3D nativa GPU e compilação SPIR-V |
| **SDL2** | zlib | Janela multiplataforma, eventos de teclado/mouse/touch |
| **tinygltf** | MIT | Decodificação completa de buffers/accessors glTF 2.0 + texturas |
| **Dear ImGui** | MIT | Interface visual do editor (docking, inspector, hierarquia) |
| **miniaudio** | MIT-0 / Public Domain | Backend de áudio multiplataforma (Windows/Linux/Android AAudio) |
| **Android NDK r26+** | Apache 2.0 | Compilação ARM64 (`libnexus_android.so`) sem Java no núcleo |

Nenhuma assinatura ou API paga é obrigatória.
