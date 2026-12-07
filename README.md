# EL5805 — Procesamiento Digital de Señales
## Proyecto 2: Osciloscopio y analizador de espectro

Escuela de Ingeniería Electrónica · Instituto Tecnológico de Costa Rica  
Prof. Pablo Alvarado · v0.23.0

**Grupo MIB · II Semestre 2026**

| Integrante | Carné |
|---|---|
| José Bernardo Barquero Bonilla | 2023150476 |
| Mariano Andrés Mora León | 2023066684 |
| Isaac Alberto Vanderlucht López | 2022206825 |

---

## Implementación del grupo

<!--
Generado por: Claude Opus 5.5 (Anthropic)
Guiado por: José Barquero
Razón guía: presentar el trabajo del grupo sobre el código base del
  profesor, sin modificar ni quitar el texto original del README.
-->

Esta sección describe lo que el grupo construyó sobre el código base. El
resto del README es el original del profesor y se conserva sin cambios.

### Qué hace la aplicación

`pds_spec` captura una señal (micrófono o archivos), la pasa por la ruta
del Proyecto 1 y muestra los dos canales en tres instrumentos:

- **Canal A:** la señal antes de la ruta.
- **Canal B:** la salida de la ruta: filtro de red → ecualizador de 10
  bandas → volumen → línea de retardo (eco o rebote). Cada etapa se
  habilita y configura desde la GUI y cambia de configuración con un
  crossfade, sin clics.

La ventana tiene cuatro pestañas:

| Pestaña | Qué ofrece |
|---|---|
| Controles de audio | Fuente (micrófono o archivo, con pausa y posición) y las etapas de la ruta B |
| Osciloscopio | Retícula 10×8, escalas 1-2-5, historial de 10 s, disparo (fuente, nivel, pendiente, modos inactivo/automático/normal/único, posición), traza mín/máx por píxel o interpolada de banda limitada y autoescala |
| Analizador de espectro | Magnitud calibrada de X, Y o ambos, o H = Y/X; vista lineal o logarítmica; fase referida al disparo; disparo normal y único |
| Espectrograma | A, B o ambos; T_w de 5 a 500 ms y traslape de 0 a 90 %; eje lineal o logarítmico; mapa de color perceptual en dBFS con barra |

### Cómo está organizado

```
hilo de audio      fuente → tap A → filtro de red → ecualizador → volumen
                   → retardo → tap B → cola SPSC sin bloqueos {A, B}
hilo de instrumentos (app::instrument_worker)
                   vacía la cola → osciloscopio, analizador, espectrograma
                   → cuadros en búferes triples (app::instrument_link)
hilo de la GUI (Qt) lee los cuadros, dibuja y envía los ajustes
```

- El hilo de audio no reserva memoria, no bloquea, no hace E/S y no crea
  planes de FFTW (NFR-1).
- A y B viajan juntos, bloque a bloque y alineados a la muestra (NFR-2).
- Los instrumentos (`instruments::mib_oscilloscope`,
  `mib_spectrum_analyzer`, `mib_spectrogram`) no usan Qt ni crean hilos
  y se crean en `src/instruments/factory.cpp` (CON-2, CON-3).
- Ninguna frecuencia de muestreo está fija en el código (CON-6).

### Compilar, probar y medir

Además de los comandos de [Quick start](#quick-start):

```bash
# Revisión completa antes de un PR: formato, -Werror, ASan + UBSan y pruebas
./scripts/check.sh develop

# Pruebas con sanitizers a mano (debugoptimized: la suite tarda ~2 min)
meson setup build-asan -Dbuildtype=debugoptimized -Dwerror=true \
  -Db_sanitize=address,undefined -Db_lundef=false
meson compile -C build-asan
meson test -C build-asan --print-errorlogs

# Solo las pruebas de un instrumento
./build-asan/test_pds --gtest_filter='Oscilloscope*'
./build-asan/test_pds --gtest_filter='SpectrumAnalyzer*:SpectrumPhase*:SpectrumResponse*'
./build-asan/test_pds --gtest_filter='Spectrogram*'

# Costo por cuadro de cada instrumento (NFR-22), en release
meson setup build-release -Dbuildtype=release
meson compile -C build-release bm_dsp
./build-release/bm_dsp --benchmark_filter='Oscilloscope|SpectrumAnalyzer|Spectrogram'

# Regenerar los datos de las gráficas del informe
meson compile -C build-release informe_graficas_analizador \
  informe_graficas_espectrograma informe_nfr_espectrograma
./build-release/informe_graficas_analizador doc/informe/datos
./build-release/informe_graficas_espectrograma doc/informe/datos
./build-release/informe_nfr_espectrograma doc/informe/datos doc/informe/figuras
```

### Documentación del grupo

| Tema | Dónde |
|---|---|
| Arquitectura base (ruta B, canales A y B, hilos) | [`doc/design/arquitectura-base.md`](doc/design/arquitectura-base.md) |
| Osciloscopio | [`doc/osciloscopio/`](doc/osciloscopio/README.md) |
| Analizador de espectro | [`doc/analizador/`](doc/analizador/README.md) y [`doc/design/analizador-metodo.md`](doc/design/analizador-metodo.md) |
| Fase y respuesta en frecuencia | [`doc/fase-respuesta/`](doc/fase-respuesta/README.md) |
| Espectrograma | [`doc/espectrograma/espectrograma.md`](doc/espectrograma/espectrograma.md) |
| Tiempo real e integración | [`doc/system_integration/tiempo-real.md`](doc/system_integration/tiempo-real.md) |
| Gráficas del informe | [`doc/informe/`](doc/informe/README.md) |
| Ramas, commits, PR y CI | [`doc/development/`](doc/development/) |
| Uso de IA | [`IA_MANIFEST.txt`](IA_MANIFEST.txt) |

La referencia de clases y funciones se genera con Doxygen (`ninja docs`,
ver [Documentation](#documentation)).

---

## Overview

This repository provides the infrastructure for a real-time audio
processing platform.  Student teams build on it a two-channel
measurement instrument: an oscilloscope, a spectrum analyzer and a
spectrogram that
observe the signal before the processing path (channel A) and after it
(channel B).  The processing path holds the stages of Project 1.

The instruments are declared as abstract interfaces in
`include/instruments/`.  Until each team writes its own, provisional
implementations take their place, so that everything builds and runs
from the start: they hand over empty frames.

The platform supports three audio backends (JACK, PipeWire, and ALSA),
two sample types (`float` and `dsp::q15_t`), and a Qt6 GUI with audio
source selection and volume control.  The GUI of the instruments is
part of each team's work.

---

## Architecture

```
main.cpp
 └─ audio_engine<float>
      ├─ audio_backend      (jack_backend OR pipewire_backend OR alsa_backend)
      ├─ routed_audio_source<float>
      └─ audio_pipeline<float>
           └─ volume<float>          ← reference implementation
                                       (add the stages of Project 1)

instruments::make_oscilloscope()      → instruments::oscilloscope
instruments::make_spectrum_analyzer() → instruments::spectrum_analyzer
instruments::make_spectrogram()       → instruments::spectrogram
                                         (your classes; no Qt, no threads)
```

### Design decisions

**Two PCM handles for ALSA.**
The ALSA backend opens separate capture and playback handles rather
than using full-duplex mode.  This improves portability across
consumer sound card drivers.

**PipeWire backend uses separate capture and playback streams.**
The PipeWire backend creates one `pw_stream` for capture and one for
playback.  Buffer geometry (sample rate, block size) is negotiated
with the server at connection time.

**Stereo output, mono processing.**
All DSP runs on a single mono channel.  The ALSA and JACK backends
duplicate the mono output to all physical playback channels before
writing to hardware.

---

## Quick start

### Prerequisites

| Package | Ubuntu/Debian | Fedora |
|---------|---------------|--------|
| C++20 compiler | `g++ >= 12` or `clang++ >= 14` | same |
| Meson + Ninja | `meson ninja-build` | `meson ninja-build` |
| JACK | `libjack-jackd2-dev` | `jack-audio-connection-kit-devel` |
| ALSA | `libasound2-dev` | `alsa-lib-devel` |
| PipeWire | `libpipewire-0.3-dev` | `pipewire-devel` |
| Doxygen | `doxygen graphviz` | `doxygen graphviz` |
| sndfile | `libsndfile1-dev` | `libsndfile-devel` |
| FFTW (single precision) | `libfftw3-dev` | `fftw-devel` |
| Qt6 | `qt6-base-dev` | `qt6-qtbase-devel` |
| Boost | `libboost-program-options-dev` | `boost-devel` |
| GTest | `libgtest-dev` | `gtest-devel` |
| Google Benchmark | `libbenchmark-dev` | `google-benchmark-devel` |

### Build

Both audio backends are compiled into the same binary; the backend
is selected at runtime via a command-line flag.

```bash
meson setup builddir
cd builddir && ninja
```

### Run

```bash
# No backend specified — probes the system and recommends one
cd builddir && ./pds_spec

# JACK backend — jackd must be running (start with qjackctl)
cd builddir && ./pds_spec --jack

# JACK via PipeWire bridge (Kubuntu 26.04 with PipeWire/JACK coexistence)
cd builddir && pw-jack ./pds_spec --jack

# PipeWire backend — no separate server needed on Ubuntu 24.04+
cd builddir && ./pds_spec --pipewire

# ALSA backend — direct hardware access, no server needed
cd builddir && ./pds_spec --alsa

# Preload an audio file
cd builddir && ./pds_spec --jack --files ../samples/test.wav

# Full options
cd builddir && ./pds_spec --help
```

### Tests

```bash
cd builddir && ninja test
# With verbose output:
cd builddir && ./test_pds --gtest_verbose
```

### Benchmarks

```bash
cd builddir && ./bm_dsp
```

### Documentation

```bash
cd builddir && ninja docs
```

HTML output is written to `builddir/docs/html/index.html`.  Open it in
any browser.  Requires `doxygen` and `graphviz` (for call graphs).
If either is missing, the `docs` target will not be generated — Meson
prints a message during `setup` indicating whether it was found.



---

## System setup for real-time audio

Users must belong to the `audio` group to allow the audio thread to
raise its scheduling priority:

```bash
sudo usermod -aG audio $USER
# Log out and back in for the change to take effect.
```

For JACK, a recommended `/etc/security/limits.d/99-audio.conf`:

```
@audio  -  rtprio   95
@audio  -  memlock  unlimited
```

---

## Student tasks

The tasks are specified in the statement of the project; this section
says where they go in the code.  Write your work as classes in files of
your own: `src/main.cpp` only creates the objects and connects them,
and nothing of the processing goes there.

**Instruments.**  Write a class derived from `instruments::oscilloscope`
(`include/instruments/oscilloscope.h`) and one derived from
`instruments::spectrum_analyzer`
(`include/instruments/spectrum_analyzer.h`) and one derived from
`instruments::spectrogram` (`include/instruments/spectrogram.h`), for
example under
`include/instruments/` and `src/instruments/`, and add their sources to
`instrument_sources` in `meson.build`.  The three functions of
`src/instruments/factory.cpp` create the instruments; today they create
the provisional implementations of
`include/instruments/provisional_instruments.h`.  Change them to create
objects of your classes.  The evaluation harness creates the
instruments only through these functions and uses them only through
the interfaces, so read their documentation carefully: it defines
units, coordinates and the meaning of every call.

**Interfaces.**  You may add operations to the instrument interfaces,
but keep their existing operations, signatures and documented
behaviour, and keep them abstract: your classes derive from them.  The
instruments must work without Qt, without an audio server and without
creating threads of their own: the application decides in which thread
they run.

**Channels.**  Channel A is the signal of the source before the
processing path, and channel B the signal at its output.  How the
samples of both channels reach the instruments is your design; the
code base provides no tap.

**Processing path.**  Bring the equalizer, the delay line and the mains
hum filter of Project 1, from the repository of any member of the team,
as stages (`dsp::audio_processor`) in their own files; add their
sources to `dsp_sources` and the stages to the pipeline in
`src/main.cpp`.  The frequency-domain filter of Homework 3 may be added
too, with its own files; that part is optional.

**GUI.**  The displays and controls of both instruments, and the
controls of the stages, are yours to design under `include/ui/` and
`src/ui/`.

**Block size.**  The block size given to `prepare()` holds for the whole
run: every block a stage receives has exactly that size.  If the audio
server changes it, the backend stops the program with an error.

**Graphs.**  Keep in the repository the program or script that produces
the graphs of the report from frames of your instruments, for example
under `scripts/`.

**Quality checks.**  The grading builds without warnings, checks the
format and runs the tests under the sanitizers, as you can:

```bash
meson setup build-asan -Db_sanitize=address,undefined -Db_lundef=false
ninja -C build-asan && meson test -C build-asan
clang-format --dry-run --Werror src/instruments/my_scope.cpp  # every file of yours
```

### Files that must not be modified

- The existing files under `include/core/` and `src/core/`.  You may
  add files there, such as the helpers your Project 1 stages need.
- `include/dsp/volume.h` (reference implementation — read it, do not change it).
- The existing files under `include/backends/` and `src/backends/`.
- The existing operations of the interfaces in `include/instruments/`
  (see **Interfaces** above).
- The existing tests in `tests/`: do not change or remove them.  Add
  yours in new files, one per component, following the naming
  convention (`tests/test_<component>.cpp`).

---

## Sample types

| Type | Description | Range |
|------|-------------|-------|
| `float` | IEEE 754 single precision | [−1.0, +1.0] |
| `dsp::q15_t` | Q1.15 signed 16-bit fixed-point | [−32768, +32767] |

See `include/core/audio_types.h` for conversion functions
(`to_q15`, `to_float`) and saturating arithmetic helpers
(`add_q15`, `sub_q15`, `mul_q15`).

---

## Template system

This codebase makes extensive use of C++20 templates.

**`SampleConcept`** — constrains template parameters to `float` or
`q15_t`.  Any class templated on `SampleType` produces a clear
compile-time error for unsupported types.

**Explicit template specialisation** — used in `dsp::volume` to
provide different implementations for `float` (IEEE multiply) and
`q15_t` (saturating fixed-point multiply).

---

## File index

```
include/
  core/
    aligned_allocator.h    Stateless over-aligned heap allocator
    aligned_vector.h       vector16/32/64<T> aliases (include for convenience)
    audio_types.h          Q1.15 type, SampleConcept, fixed-point helpers
    audio_processor.h      Pure abstract base class for DSP stages
    audio_pipeline.h       Chain of audio_processor pointers
    audio_engine.h         Connects backend + source + pipeline
    audio_source.h         File / microphone routing
    audio_file_reader.h    Reads audio files for playback
    prealloc_ringbuffer.h  Preallocated SPSC ring buffer
    impulse_response_file.h  Reads and writes impulse responses (WAV files)
    spsc_sample_queue.h    Lossless SPSC queue of samples
    stream_resampler.h     Band-limited resampler without drift
  dsp/
    volume.h               Gain stage            ← REFERENCE IMPLEMENTATION
  instruments/
    instrument_types.h     Channels and trigger events
    oscilloscope.h         Oscilloscope interface (to implement)
    spectrum_analyzer.h    Spectrum analyzer interface (to implement)
    spectrogram.h          Spectrogram interface (to implement)
    factory.h              Creation of the three instruments
    provisional_instruments.h  Provisional instruments (empty frames)
  backends/
    audio_backend.h        Base class of the drivers (liveness, xruns)
    backend_probe.h        Runtime audio server detection
    backend_selection.h    --jack/--pipewire/--alsa, rate of the server
    alsa_backend.h         ALSA driver
    alsa_transfer.h        Block transfer with xrun recovery (ALSA)
    jack_backend.h         JACK driver
    pipewire_backend.h     PipeWire native driver
  ui/
    mainwindow.h           Qt6 main window

src/
  core/
    audio_engine.cpp
    audio_file_reader.cpp
    impulse_response_file.cpp
    spsc_sample_queue.cpp
    stream_resampler.cpp
  dsp/
    volume.cpp             ← REFERENCE IMPLEMENTATION
  instruments/
    factory.cpp            Creates the instruments: change it
    provisional_instruments.cpp  Provisional instruments
  backends/
    backend_probe.cpp
    backend_selection.cpp
    alsa_backend.cpp
    jack_backend.cpp
    pipewire_backend.cpp
  ui/
    mainwindow.cpp
    mainwindow.ui
  main.cpp                 pds_spec: builds the pipeline, opens the GUI

doc/
  Doxyfile.in            Doxygen configuration template

tests/
  test_infrastructure.cpp  Infrastructure tests — DO NOT REMOVE
  test_fixed_point.cpp     Fixed-point arithmetic tests
  test_instruments.cpp     Tests of the factory and the provisional
                           instruments
  test_impulse_response_file.cpp  Tests of the impulse response reader
  test_spsc_sample_queue.cpp  Tests of the sample queue
  test_audio_source.cpp    Tests of the routed audio source
  test_stream_resampler.cpp  Tests of the resampler
  test_audio_file_reader.cpp  Tests of the audio file reader
  test_audio_backend.cpp   Tests of the base class of the drivers
  test_backend_selection.cpp  Tests of the backend selection
  test_jack_backend.cpp    Tests of the JACK backend (need a running
                           JACK server; skipped without one)
  test_alsa_transfer.cpp   Tests of the ALSA xrun recovery
  wav_test_utils.h         Temporary WAV files for tests

benchmarks/
  bm_dsp.cpp               Google Benchmark harness
```

---

## License

BSD 3-Clause.  See individual source file headers.
