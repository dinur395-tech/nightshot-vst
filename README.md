# VENOM — VST3

Plugin de producție pentru FL Studio: ia un loop și îl face mai dark, mai rapid,
mai haotic sau mai hard, cu multe efecte de producție într-o singură interfață
Blood Red. Toate butoanele se pot automatiza în FL (click dreapta pe buton →
Create automation clip, după ce miști butonul o dată).

## Butoane

### MACRO (rândul mare)
- **DARK** — întunecă sunetul: taie înaltele, adaugă greutate pe bass și saturație.
- **SPEED** — viteza bucăților de loop: mijloc = normal, stânga = half-time, dreapta = dublu.
- **CHAOS** — bucăți aleatorii, reverse din când în când, viteze schimbate brusc.
- **HARD** — distorsiune + bitcrush + sunet murdar. Bun pe 808 și drums.
- **MIX** — cât efect auzi față de sunetul original.

### TONE
- **FILTER** — ca un DJ filter: stânga = lowpass (închis, dark), mijloc = deschis, dreapta = highpass (subțire, pentru build-up).
- **DRIVE** — saturație caldă, analogică.
- **WIDTH** — lățime stereo: stânga = mono îngust, mijloc = normal, dreapta = super larg.
- **GATE** — trance gate sincronizat pe tempo, taie loop-ul ritmic pe 16-imi.
- **PITCH** — urcă/coboară loop-ul până la o octavă (+/- 12 semitonuri), fără să schimbe tempo-ul.
- **FREEZE** — îngheață ultima jumătate de beat și o ține în buclă, ca un pad infinit.

### MOD
- **TREMOLO** — volum care pulsează sincronizat cu tempo-ul (8-imi), ușor stereo.
- **PHASER** — sweep spațial clasic, sincronizat cu tempo-ul.
- **SUB** — greutate extra pe sub-bass.
- **AIR** — strălucire pe înalte.
- **PUNCH** — accentuează atacul sunetelor (transienți mai tari).
- **GLUE** — compresie/limitare care lipește totul și ridică volumul.

### FX
- **DELAY** — ecou sincronizat cu BPM-ul (dotted eighth, ca în trap).
- **REVERB** — spațiu, ca într-o cameră mare și întunecată.
- **STUTTER** — repetă bucăți scurte de loop, ritmic, pe tempo.
- **BUILD-UP** — urcare înainte de drop, pe 2 măsuri. Pune-l pe automatizare.
- **REVERSE** — bucăți de loop cântate invers.
- **CHOP** — taie loop-ul în bucăți și le rearanjează aleatoriu.

### Altele
- **LEVEL IN / OUT** — metere de volum la intrare și ieșire.
- **RANDOM** — amestecă toate setările în valori muzicale, pentru inspirație rapidă.
- **Preseturi** (10): Dark Trap, Half Time, Chaos, Build-Up Drop, Reverse Void,
  Hard 808, Underwater, Rage, Vintage, Space. Le schimbi din butoanele de jos
  sau cu săgețile < > de sus.

## Cum îl instalezi în FL Studio (Windows)

1. Descarcă artefactul `VENOM-Windows-VST3` din GitHub Actions și dezarhivează-l.
   Înăuntru e folderul `VENOM.vst3`, gata de copiat, fără redenumiri.
2. Copiază `VENOM.vst3` în: `C:\Program Files\Common Files\VST3`
3. În FL Studio: **Options → Manage plugins → Find installed plugins**.
4. Caută **VENOM** în lista de efecte și pune-l pe canalul cu loop-ul.

## Cum obții fișierul .vst3 pentru Windows

Proiectul are un workflow GitHub Actions (`.github/workflows/build-windows.yml`):
**Actions → Build VENOM (Windows VST3) → Run workflow**, iar la final descarci
artefactul `VENOM-Windows-VST3`.

Manual, pe Windows cu Visual Studio 2022 și CMake:
```
git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target VENOM_VST3
```
Rezultatul e în `build/VENOM_artefacts/Release/VST3/VENOM.vst3`.

## Structura proiectului
- `Source/PluginProcessor.cpp` — tot sunetul (DSP).
- `Source/PluginEditor.cpp` — interfața Blood Red.
- `CMakeLists.txt` — configurația de build (JUCE 8, VST3 + Standalone).
