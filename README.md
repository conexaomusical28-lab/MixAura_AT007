# MIX AURA AUTO TUNE 007

Real-time vocal pitch correction plugin (VST3, Windows x64) — C++17, JUCE 8, CMake. Pitch correction only: no effects.

## Controls
- **Correção de Voz (pré-correção)**: detecta a frequência fundamental, quantiza a nota para a escala selecionada e calcula o ajuste antes do deslocamento de pitch (PSOLA). É a etapa de correção de afinação do próprio Auto-Tune, não um segundo plugin em cascata.
- **Retune Speed** (0–400 ms): how fast notes snap to the target.
- **Humanize**: keeps natural vibrato/expression around each note.
- **Flex-Tune**: the further a note is from the target, the less it is corrected (lets intentional bends through).
- **A4 Reference** (420–460 Hz): tuning reference (e.g. 432 / 440 / 442).
- **Key / Scale**: define allowed notes. **Detect Key**: click, sing/play the song, click **Apply Key**.
- **Allowed notes keyboard**: click keys to enable/disable notes (switches scale to Custom).
- **Bypass**: latency-aligned A/B against the original voice (also exposed as the host bypass).
- IN/OUT meters, central meter showing sung note, corrected note, cents and Hz.

## DSP
`Source/PitchDetection` (YIN) → `Source/PitchCorrection` (scale quantizer, corrector, TD-PSOLA shifter that preserves timbre) → `Source/DSP/TuneEngine`.
Latency ≈ 41 ms, reported to the host. The editor opens at 800 × 500 px (16:10) and can be resized proportionally. Offline tests: `tests/OfflineTest.cpp` and `tests/AudioQualityTest.cpp`.

## Build (Windows 10/11)
Requires Visual Studio 2022 (Desktop C++), CMake ≥ 3.22, Git.
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
```
Output: `build/AutoTune007_artefacts/Release/VST3/MIX AURA AUTO TUNE 007.vst3` and `.../Standalone/MIX AURA AUTO TUNE 007.exe` (test app). CI also runs pluginval and builds a ready-to-install zip (Installer/).

## Install in FL Studio
Copy the `.vst3` to `C:\Program Files\Common Files\VST3\`, then Options → Manage plugins → Find plugins. Insert on the vocal track's mixer slot.

## GitHub Actions
Push this folder as a repo root; `.github/workflows/build-windows.yml` builds, tests and uploads the VST3 artifact.

## Updating
Edit sources, bump `VERSION` in CMakeLists.txt, rebuild, run tests, replace the `.vst3` (FL Studio closed).

## Versao 2.0 - Atualizacao profissional
- Correcao natural: sem cortes entre silabas (correcao mantida em pausas curtas, retorno suave), filtro mediano contra erros de oitava, detector YIN com fallback para voz soprosa e gate em -60 dB.
- Controles: Key, Scale, Auto Key, Speed, Note Transition, Correction Amount, Humanize, Formant, Vibrato, Flex-Tune, Range, Reference Tuning, Input Gain, Output Gain, Bypass, Monitor (Corrigido / Original / Delta) e Scale Notes.
- 12 tonalidades (C, C#, D, Eb, E, F, F#, G, Ab, A, Bb, B) e 15 escalas: Chromatic, Major, Minor, Harmonic/Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatonicas, Blues, Whole Tone e Custom.
- Auto Key com indice de confianca, tom alternativo e aviso de sinal com acompanhamento/acordes.
- Nova interface: medidor de afinacao, grafico de pitch original x corrigido, teclado de notas, medidores IN/OUT.

## Acesso de desenvolvimento
Esta configuração do plugin não inclui cliente de licença, tela de ativação nem validação por senha/chave. O VST3/Standalone de desenvolvimento abre diretamente para testes na DAW. O sistema de licenças do painel de vendas é separado e não bloqueia este build.

## Revisao (08/12/2026)
- YIN: limiar de fallback subiu de 0.35 para 0.45, o detector segura melhor vozes reais soprosas ou com ruido (mais quadros detectados em gravacoes de celular).
- Testes offline (37 checks) e de qualidade de audio compilados com g++ e aprovados.
- O VST3 para Windows precisa ser compilado no Visual Studio 2022 ou pelo GitHub Actions (.github/workflows/build-windows.yml).
