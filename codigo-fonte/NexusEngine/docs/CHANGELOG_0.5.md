# Relatório de Evolução — NEXUS ENGINE 0.4 → 0.5

## Causa raiz e correção do bug `triggers=1132` da 0.4
Na versão 0.4, `PhysicsWorld::resolvePair` disparava `TriggerEnter` **dentro do loop de 4 iterações do solver** e sem rastrear o estado do frame anterior — gerando múltiplos eventos duplicados por frame.
Na **0.5**:
- Adicionados `EventType::TriggerStay` e `EventType::TriggerExit`.
- `PhysicsWorld` deduplica pares `(minId, maxId)` em um `std::set` durante todo o `fixedStep` (incluindo substeps e iterações) e dispara:
  - `TriggerEnter` exatamente **1×** ao entrar;
  - `TriggerStay` exatamente **1×** por tick enquanto permanecer dentro;
  - `TriggerExit` exatamente **1×** ao sair.

## Melhorias implementadas e testadas na 0.5
- **Física (`physics.hpp`, `physics.cpp`):**
  - Ciclo completo de triggers (`Enter` / `Stay` / `Exit`) sem duplicação.
  - **Sub-stepping anti-tunneling** (`maxSubsteps = 4`) para corpos rápidos não atravessarem paredes finas.
  - Novos testes automatizados: pilha simultânea de 3 caixas e projétil rápido (`90 m/s`) bloqueado por parede fina.
- **glTF 2.0 (`render/gltf_loader.*`):** parser JSON leve (zero dependências externas) para ler `asset.version`, `generator`, contagem e nomes de `nodes`, `meshes`, `materials`, `skins` e `animations`.
- **Áudio e Configuração (`audio/audio_engine.hpp`, `core/config.hpp`):** interface `AudioEngine` com atenuação espacial quadrática e fila de clips, mais `EngineConfig` (`key=value`) com `saveToFile`/`loadFromFile`.
- **Android (`android/CMakeLists.android.txt`):** atualizado com `gltf_loader.cpp` e todas as fontes da 0.5.

## Limitações reais (ainda não validadas neste ambiente)
- **Vulkan em janela real (SDL2):** headers `vulkan/vulkan.h` e `SDL2/SDL.h` de desenvolvimento não estão instalados neste ambiente, portanto `VulkanRenderer` continua não compilado/validado em GPU real.
- **APK Android ARM64:** Android SDK/NDK não está instalado neste ambiente; nenhum APK foi gerado ou testado em aparelho.
- **glTF binário (`.bin`/GLB) e skinning esquelético:** o parser atual lê apenas metadados JSON `.gltf`.
- **Reprodução real de áudio:** `AudioEngine` é agnóstico de backend (pronto para ligar a miniaudio/AAudio/OpenAL).
- **Editor visual gráfico (Dear ImGui):** ainda pendente; `EditorCLI` continua funcional em modo headless.
