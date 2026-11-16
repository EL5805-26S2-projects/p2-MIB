# Arquitectura base

Cómo viajan las señales desde la fuente hasta los instrumentos y la interfaz,
qué hilo hace cada cosa y por qué (milestone M0).

## Vista general

```
                     hilo de audio (tiempo real)
fuente ─► input_tap ─► hum ─► equalizer ─► volume ─► delay ─► output_tap ─► salida
 (mic/archivo)  │                                                  │
                └──── canal A (copia del bloque) ──────────────────┤
                                                                   ▼
                                                     frame_queue {A, B}
                                                     (SPSC, sin bloqueo)
                                                                   │
                     hilo de instrumentos (app::instrument_worker) ▼
                     pop ─► oscilloscope.push / spectrum_analyzer.push /
                            spectrogram.push ─► render() de cada uno
                                                                   │
                     hilo de la GUI (Qt)                           ▼
                     MainWindow: pestañas de los instrumentos y estado
                     de la captura (muestras entregadas y perdidas)
```

`app::build_processing_route()` arma la ruta en ese orden y `src/main.cpp`
solo crea y conecta los objetos (CON-5).

## Canales A y B (FR-1, FR-2, NFR-2)

- `audio_pipeline` procesa el mismo bloque etapa por etapa en el hilo de
  audio. `acquisition::input_tap` es la primera etapa y copia el bloque de la
  fuente: el canal A. `acquisition::output_tap` es la última, toma la salida
  de la ruta como canal B y empuja `{A, B}` del mismo bloque a la cola. Por
  construcción ambos canales son del mismo instante.
- Toda la ruta procesa muestra a muestra y es causal, así que B no tiene
  retardo de bloque respecto a A: el retardo de grupo de los filtros es parte
  de H(ω) y el analizador debe verlo.
- `acquisition::frame_queue` acepta un bloque completo o lo rechaza entero y
  lo cuenta en `dropped_frames()`. No se usa `dsp::spsc_sample_queue` porque
  acepta pushes parciales y no informa el espacio libre: un push parcial
  desplazaría B respecto a A para siempre. Un desfase de una muestra a
  10 kHz y 48 kHz son 75° de error de fase (NFR-13 pide ±5°).
- La cola guarda `CAPTURE_QUEUE_SECONDS` = 0,5 s y se dimensiona en
  `output_tap::on_prepare()` con la Fs del servidor (CON-6).

## Hilos

| Hilo | Qué hace | Restricciones |
|---|---|---|
| Audio (backend) | fuente, ruta, taps, `push()` a la cola | sin reservas, mutex, E/S ni planes FFTW (NFR-1) |
| Instrumentos (`instrument_worker`) | `pop()`, `push()` y `render()` de los tres instrumentos | único hilo que toca los instrumentos (interfaz no thread-safe) |
| GUI (Qt) | controles, vistas, barra de estado | lee contadores atómicos; los cuadros llegan en M5-02 |

- El hilo de instrumentos despierta cada 5 ms si la cola está vacía. Así
  renderiza mucho más seguido de lo que piden NFR-3 y NFR-16, y la cola
  aguanta 100 veces ese periodo.
- El tiempo de la señal dentro de los instrumentos es el conteo de muestras
  dividido entre Fs, nunca el reloj del sistema.
- Orden de apagado: motor de audio (productor), hilo de instrumentos
  (consumidor), fuente.

## Etapas del Proyecto 1

- `hum_filter`, `equalizer` y `delay_line` vienen de p1-mib. El filtro de red
  va primero para que el ecualizador (hasta +20 dB en 31,5 y 63 Hz) no
  amplifique el zumbido y el eco no lo recircule.
- El ecualizador descarta las bandas con f0 > 0,45·Fs (`EQ_MAX_BAND_RATIO`):
  en w0 = π el paso-banda RBJ degenera (α = 0, polo doble en z = −1) y sobre
  Fs/2 la banda tendría alias. A 32 kHz se cae la banda de 16 kHz y a 16 kHz
  también la de 8 kHz; `is_band_active()` lo informa a la GUI.
- Las tres etapas arrancan deshabilitadas, así que al iniciar B = A.

## Instrumentos (CON-2, CON-3)

- `instruments::make_*()` devuelven `mib_oscilloscope`, `mib_spectrum_analyzer`
  y `mib_spectrogram`, cada uno en sus propios archivos. En M0 son esqueletos
  que guardan la Fs y la configuración; M1, M2/M3 y M4 los completan.
- Las clases provisionales del profesor siguen compilando porque
  `tests/test_instruments.cpp` las prueba directamente.
- Los envoltorios RAII de FFTW (`fftwf_aligned_buffer`, planes y `real_fft`)
  vienen de la Tarea 3. Los planes se crean solo en el hilo de instrumentos,
  nunca en el de audio.

## Pruebas

| Componente | Archivo |
|---|---|
| Cola de cuadros | `tests/test_frame_queue.cpp` |
| Taps de captura | `tests/test_capture_taps.cpp` |
| Ruta del canal B | `tests/test_processing_route.cpp` |
| Hilo de instrumentos | `tests/test_instrument_worker.cpp` |
| Factory | `tests/test_factory.cpp` |
| Etapas P1 y FFTW | `tests/test_{biquad,…,hum_filter,fftw_wrappers,real_fft}.cpp` |