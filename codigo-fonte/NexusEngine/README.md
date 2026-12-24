# NEXUS ENGINE 1.7.0 (C++17)

Engine 3D open source e gratuita em C++17 para **DARK FOREST: Santa Bruma**, com física, câmera orbital/zoom, personagem humanoide 3D com crossfade suave, arquivos de áudio ambiente `.wav` PCM reais (`WavWriter`), opção de backend `miniaudio`, script de diagnóstico `tools/check_env.sh`, editor estruturado para SDL2 + Dear ImGui + Vulkan e preparação para Android ARM64.

## Build rápido (Headless + Testes)
```bash
make clean && make demo && make test
```
Resultado verificado no sandbox offline (`g++ 12.2.0`, `-std=c++17 -O2 -Wall -Wextra -Wpedantic`): **77 passed, 0 failed** (0 erros, 0 avisos).

## Verificar ambiente gráfico
```bash
bash tools/check_env.sh
```
Veja `docs/CHANGELOG_1.7.md` e `docs/SETUP_DESKTOP_GUI.md` para detalhes e limitações.
