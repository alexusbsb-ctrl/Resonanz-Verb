# Resonanz Verb

Reverb VST3 com **physical modeling** (rede de guias de onda digitais / Digital Waveguide Network) feito em JUCE 8.

## Recursos
- 8 guias de onda bidirecionais acoplados por uma junção de espalhamento sem perdas (Householder), simulando caminhos de ar entre superfícies da sala
- Absorção de parede/ar dependente da frequência (Damping) e ganho exato para o T60 (Decay)
- Difusão inicial (allpass), modulação lenta de comprimento (turbulência do ar), Pre-Delay, Size, Width
- Dial grande estilo rádio para dosar a quantidade (Amount / Dry-Wet com crossfade de potência constante)
- **Segurança na saída do processBlock**: `ScopedNoDenormals` (FTZ/DAZ), sanitização de NaN/Inf/denormals na entrada, nos estados internos e na saída, limiter de pico (-1 dBFS, ataque instantâneo, release 80 ms), soft clipper (tanh) e teto rígido em -0,18 dBFS; se aparecer NaN o reverb se reinicia sozinho
- Visual laranja claro "líquido", redimensionável, LED de atuação do limiter

## Compilar no GitHub (Windows)
1. Crie um repositório e envie o conteúdo desta pasta (incluindo `.github/`).
2. Abra a aba **Actions** → *Build Windows VST3* (roda a cada push ou manualmente em *Run workflow*).
3. Baixe o artefato **ResonanzVerb-Windows-VST3** e copie `Resonanz Verb.vst3` para `C:\Program Files\Common Files\VST3\`.

## Compilar localmente (Windows)
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
