# NIGHTSHOT — Loop Mangler VST3

Plugin făcut pentru Robert (D1NUBEATS). Ia un loop și îl face mai dark, mai rapid,
mai haotic sau mai hard, din câteva butoane mari. Simplu, ca Portal, dar mai ușor.

## Ce face fiecare buton

### Rândul mare (macro)
- **DARK** — întunecă sunetul: taie din înalte, adaugă greutate pe bass și puțină saturație. Cu cât mai mare, cu atât loop-ul sună mai greu și mai sumbru.
- **SPEED** — viteza bucăților de loop: la mijloc e normal, spre stânga mai lent (half-time, pitch mai jos), spre dreapta mai rapid (pitch mai sus).
- **CHAOS** — haos controlat: bucăți aleatorii de loop, reverse din când în când, viteze schimbate brusc.
- **HARD** — agresivitate: distorsiune, bitcrush și sunet mai „murdar”. Bun pe 808 și drums.
- **MIX** — cât efect auzi față de sunetul original. La 100% auzi doar efectul.

### Rândul FX
- **DELAY** — ecou sincronizat cu BPM-ul din FL (dotted eighth, ca în trap).
- **REVERB** — spațiu, ca într-o cameră mare și întunecată.
- **STUTTER** — repetă bucăți scurte de loop, ritmic, pe tempo.
- **BUILD-UP** — urcare înainte de drop: bucățile se scurtează treptat și sunetul se subțiază în sus, pe 2 măsuri. Pune-l pe automatizare înainte de drop.
- **REVERSE** — bucăți de loop cântate invers.
- **CHOP** — taie loop-ul în bucăți și le rearanjează aleatoriu.

### Preseturi
Dark Trap, Half Time, Chaos, Build-Up Drop, Reverse Void, Hard 808.
Apasă un preset și toate butoanele se pun singure. De acolo ajustezi tu.

Toate butoanele se pot automatiza în FL Studio (click dreapta pe buton → Create automation clip, după ce miști butonul o dată).

## Cum îl instalezi în FL Studio (Windows)

1. Ai nevoie de fișierul `NIGHTSHOT.vst3` (folderul cu extensia .vst3, compilat pentru Windows).
2. Copiază-l în: `C:\Program Files\Common Files\VST3`
3. În FL Studio: **Options → Manage plugins → Find installed plugins** (rescan).
4. Caută **NIGHTSHOT** în lista de efecte și pune-l pe canalul cu loop-ul.

## Cum obții fișierul .vst3 pentru Windows

Varianta ușoară (fără să instalezi nimic): proiectul are un workflow GitHub Actions
(`.github/workflows/build-windows.yml`). Dacă urci proiectul pe GitHub, mergi la
**Actions → Build NIGHTSHOT (Windows VST3) → Run workflow**, iar la final descarci
artefactul `NIGHTSHOT-Windows-VST3`. Înăuntru e `NIGHTSHOT.vst3` gata de instalat.

Varianta manuală, pe un PC Windows cu Visual Studio 2022 și CMake:
```
git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target NIGHTSHOT_VST3
```
Rezultatul e în `build/NIGHTSHOT_artefacts/Release/VST3/NIGHTSHOT.vst3`.

## Structura proiectului
- `Source/PluginProcessor.cpp` — tot sunetul (DSP): slice engine, delay, reverb, dark, hard.
- `Source/PluginEditor.cpp` — interfața mov.
- `CMakeLists.txt` — configurația de build (JUCE 8, VST3 + Standalone).
