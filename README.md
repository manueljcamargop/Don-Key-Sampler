<p align="center">
  <img src="assets/branding/don-key-icon-256.png" alt="Don-Key Plugins Logo" width="140" />
</p>

# Don-Key Sampler — Laboratorio Híbrido de Diseño Sonoro (VST3 / Standalone)

**Don-Key Sampler** es un sampler híbrido multicapa orientado a **diseño sonoro**, con un enfoque **pedagógico y de calidad profesional**, desarrollado en **C++20 / JUCE 9** bajo licencia libre **GPLv3** para la colección **Don-Key Plugins** (por **Manuel Camargo**).

Combina en paralelo un **Motor Granular (Capa A)** y un **Sampler Clásico / Ataque (Capa B)** con flujo de señal explícito de izquierda a derecha y **Modo Aprendizaje** integrado con explicaciones basadas en física acústica y procesamiento digital de señales (DSP).

> © 2026 **Manuel Camargo — Don-Key Plugins** · Ver [LICENSE](LICENSE).

---

## Arquitectura del Proyecto

Separación estricta entre DSP, estado/gestión de muestras e interfaz gráfica:

- `Source/DSP/`: Tipos base y motores de audio (Granular, Sampler Clásico, Filtros LP/HP/Comb/Formant, Modulación y FX Master).
- `Source/Core/`:
  - `ParameterLayout`: Árbol completo de parámetros en `juce::AudioProcessorValueTreeState` (APVTS) y diccionario pedagógico de física del sonido.
  - `SampleManager`: Decodificador asíncrono fuera del hilo de audio (`WAV`, `AIFF`, `FLAC`) con acceso **100 % lock-free** desde `processBlock()` mediante ranuras atómicas con conteo de lectores (`AudioThreadSampleLease`, cero *allocations* y cero `free()` en tiempo real).
  - `PluginProcessor`: Esqueleto del procesador de audio, punteros atómicos cacheados y serialización de presets/rutas de muestras.
- `Source/UI/`:
  - `PluginEditor`: Interfaz redimensionable con carga *Drag & Drop* de muestras por capa, vista previa de forma de onda, controles enlazados a APVTS y interruptor de **Modo Aprendizaje** (tooltips físicos).
- `Tests/`: Suite automatizada de tests unitarios y de concurrencia (`CTest`).

---

## Hoja de Ruta por Fases

- [x] **Fase 1 (Base & Arquitectura):** `CMakeLists.txt` multiplataforma (`VST3` + `Standalone`), estructura `Source/{DSP,Core,UI}`, `APVTS` para Capa A (Granular) y Capa B (Clásica), `SampleManager` thread-safe lock-free y verificación con `CTest`.
- [x] **Fase 2 (Motor Granular — Capa A):** `GranularEngine` en tiempo real (8 voces MIDI, pool de 256 granos, ventana Hann tabulada, interpolación Hermite, spawn con precisión de muestra), `Position`, `Grain Size`, `Density`, `Jitter` (posición, tiempo y paneo), `Pitch` independiente del tiempo con compensación de sample-rate, ADSR de amplitud, teclado MIDI en pantalla, visualizador de forma de onda con partículas de granos en vivo y suite de pruebas DSP (afinación por Goertzel, polifonía, hot-swap, CPU).
- [x] **Fase 3 (Sampler Clásico + Filtros + Modulación + FX Master):** Capa B (`ClassicSamplerEngine`, 8 voces, `Start/End/Loop`, `Classic Repitch` on/off), filtros (`Low-Pass`, `High-Pass`, `Comb`, `Formant` A–E–I–O–U), `ModulationMatrix` (`ADSR 2`, 2 LFOs con 5 formas, `Envelope Follower`, 4 Macros asignables), cadena Master (`Saturación`, `Pitch Shifter`, `Short Metallic Delay`, `Freeze Reverb`), 66 parámetros APVTS con tooltips pedagógicos y suite de pruebas DSP.
- [x] **Fase 4 (UI Pedagógica Avanzada — v1.0.0):** Estilo nativo JUCE **"Estudio / Hardware Don-Key"** (`DonKeyLookAndFeel`: aluminio cepillado oscuro, perillas metálicas con arco luminoso, interruptores LED y pantallas tipo osciloscopio), logo Don-Key integrado, barra superior con **4 Macros grandes** y selector de destino, flujo estricto izquierda → derecha exponiendo los 66 parámetros, visualizador de granos en vivo (Capa A) y ventana `Start/End` + playhead (Capa B), teclado MIDI y **Modo Aprendizaje** con tooltips físicos en español.

---

## Compilación (Linux / macOS / Windows)

### Requisitos previos
- **CMake** >= 3.22 y compilador compatible con **C++20** (`g++`, `clang++` / Xcode, o MSVC Visual Studio 2022).
- En Ubuntu / Debian:
  ```bash
  sudo apt-get install -y build-essential cmake ninja-build pkg-config \
    libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
    libxi-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev libcurl4-openssl-dev
  ```

### Configurar, compilar y ejecutar tests
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 4
ctest --test-dir build --output-on-failure
```

En **macOS Universal (`arm64` + `x86_64`)**:
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release -j 4
```

En **Windows (`x64`, Visual Studio 2022)**:
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release -j 4
```

---

## Créditos y Licencia

- **Autor:** © 2026 Manuel Camargo — **Don-Key Plugins**
- **Licencia:** **GNU General Public License v3.0 (GPLv3)** — ver [LICENSE](LICENSE).
