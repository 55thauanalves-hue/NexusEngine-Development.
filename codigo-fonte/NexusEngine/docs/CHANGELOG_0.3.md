# Relatório de Evolução — NEXUS ENGINE 0.2 → 0.3

## Diagnóstico da versão 0.2
- Todas as colisões eram **AABB-vs-AABB** (esferas colidiam como cubos invisíveis, fazendo a esfera flutuar sobre a quina do jogador no preview 0.2).
- Terreno só era amostrado no ponto central `(x, z)` da entidade.
- Sem modelos de cenário (árvores, rochas, casas), sem controlador de personagem, sem câmera em 1ª/3ª pessoa.
- `SoftwarePreview` não tinha specular, iluminação hemisférica, luzes pontuais, sombras nem névoa atmosférica.
- `EditorCLI` tinha comandos básicos (sem `move`, `scale`, `color`, `collider`, `scatter`, `quality`, `stats`, `ai_diagnose`).
- `NexusAI` não tinha confirmação explícita para ações destrutivas, diagnóstico de cena nem geração de scripts.

## Melhorias implementadas na 0.3
- **Física (`physics.cpp`, `entity.hpp`):** `ColliderType` (`Box`, `Sphere`, `Capsule`), colisões reais **Sphere-vs-Sphere**, **Sphere-vs-Box** (closest-point) e **Box-vs-Box**, raycast em esferas e amostragem de terreno com footprint para inclinações.
- **Gráficos e PBR (`lighting.hpp`, `software_preview.cpp`, `pbr_basic.frag`):** `RenderSettings` com presets Android (`Low`, `Medium`, `High`), luz direcional solar, luzes pontuais (`PointLight`), iluminação hemisférica (céu/chão), brilho specular PBR, sombras projetadas simples e névoa exponencial. Shader GLSL 450 atualizado com ACES tone mapping.
- **Mundo 3D (`mesh.cpp`, `world_builder.*`):** geradores procedurais de **árvores, rochas e casas** + `WorldBuilder` com snap automático à altura do terreno.
- **Personagens e câmeras (`character.*`, `camera.*`):** `CharacterController` com input unificado mobile/desktop, máquina de estados (`Idle`, `Walk`, `Run`, `Jump`, `Fall`), bobbing procedural e câmera em `FirstPerson` e `ThirdPerson`.
- **Editor (`editor_cli.*`):** comandos `inspect`, `move`, `scale`, `color`, `mesh`, `collider`, `scatter`, `quality`, `stats` e `ai_diagnose`.
- **NEXUS AI (`nexus_ai.*`):** transparência explícita sobre `backendMode()` (`LocalRuleEngine`, sem LLM externo conectado), confirmação obrigatória de 1 uso antes de ações destrutivas (`clearSceneSafely`), `runDiagnostics()` e `generateScript()`.
- **Android (`android/`):** adicionado `AndroidManifest.xml` (`NativeActivity`, `android:hasCode="false"`) e `docs/ANDROID_BUILD.md`.
- **Serialização (`scene.cpp`):** formato `NEXUS_SCENE 3` mantendo leitura retrocompatível de `NEXUS_SCENE 2`.

## O que ainda NÃO está implementado (limitações reais)
- **Swapchain/pipeline Vulkan em janela real:** `VulkanRenderer` inicializa `VkInstance`/`VkDevice`/fila/command pool e carrega SPIR-V quando compilado com `-DNEXUS_ENABLE_VULKAN=ON`, mas ainda não cria swapchain/render pass/presentação com SDL2/GLFW/`ANativeWindow`.
- **APK Android:** não gerado porque o Android SDK/NDK não está instalado neste ambiente.
- **Editor visual gráfico (Dear ImGui sobre Vulkan)** e **animação esquelética (glTF skinning)**.
- **Cliente HTTP para LLM local (ex.: Ollama):** endpoint configurável, mas conexão de rede ainda não implementada.
- **Colisão Capsule-vs-Box/Capsule completa** (o enum existe; no solver atual, cápsula ainda usa caminho box até a 0.4).
