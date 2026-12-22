# Mix Bus Processor: arquitetura (versão 0.2.0)

## Fluxo de sinal
Input (ganho) → Pre-EQ (LOW shelf 120 Hz, MID peaking 1 kHz, HIGH shelf 8 kHz)
→ Character (saturação com mix pelo AMOUNT, excitação acima de 3 kHz)
→ Multibanda LR4 (200 Hz e 2,5 kHz) com compressão por banda, detecção INT ou EXT
→ Stereo (M/S, largura pelo WIDTH x AMOUNT, correlação medida)
→ OUTPUT (ganho) → Adaptive Limiter (lookahead 1,5 ms, teto −0,3 dBFS, clamp final)
→ medidor de saída.

## Controles
- AMOUNT 0–200 %: 0 % zera saturação, excitação, compressão e desvio de largura. 100 % é a referência.
- WIDTH: largura estéreo; no AMOUNT 0 % não tem efeito.
- LIMITER: ganho de entrada do limiter, com liga/desliga próprio.
- Sidechain EXT: usa o bus de sidechain só para detecção da dinâmica multibanda. O sinal principal não é substituído.

## Estado
Implementado e testado no núcleo DSP (`tests/test_main.cpp`): medidores, filtros, neutralidade a 0 %,
crossover, sidechain INT/EXT, largura e mono, limiter e NaN.
Compilado no Linux (JUCE 8.0.4). Não testado ainda: build Windows no GitHub Actions e carregamento no FL Studio.

## Valores provisórios (calibrar por escuta e testes)
- Limiares do multibanda: LOW −20 dB, MID −18 dB, HIGH −16 dB.
- Frequências de crossover, shelves e presets iniciais.
- Não há indicadores verde de "sweet spot": dependem de testes próprios ainda não feitos.
- LUFS não está incluído.

## Dependências e compilação
JUCE 8.0.4 via FetchContent. GitHub Actions, runner windows-latest, Visual Studio 2022, x64, Release.
