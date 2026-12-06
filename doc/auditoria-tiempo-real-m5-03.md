# Auditoría del hilo de audio — M5-03 (#47)

<!--
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: registrar la auditoría estática del callback y sus etapas para
  verificar NFR-1 en el hito M5-03.
-->

## Alcance y método

Se siguió el callback desde `dsp::audio_engine::process_callback()` y cada
operación que este invoca: selección de fuente, `dsp::audio_pipeline::process()`,
las etapas de la ruta B, ambos taps de adquisición y la publicación de `{A, B}`.
También se siguió la ruta de inicialización para identificar dónde se reservan
los buffers. El servidor solo entrega spans al callback; sus implementaciones
no se modificaron ni se incluyen en esta revisión de código de aplicación.

La revisión es estática y cubre las implementaciones actuales en el repositorio.
No mide plazos de callback ni sustituye una ejecución con PipeWire/JACK.

## Recorrido auditado

| Orden | Función / componente | Trabajo del callback | Memoria, sincronización y E/S |
| --- | --- | --- | --- |
| 1 | `audio_engine::process_callback()` | Obtiene el bloque de fuente y lo entrega al pipeline. | No reserva memoria, toma locks ni hace E/S. |
| 2 | `pausable_audio_source::next_block()` | Lee indicadores atómicos; devuelve silencio preasignado si está en pausa; en otro caso delega en `routed_audio_source`. Incrementa el contador de posición con un atómico cuando corresponde. | El vector de silencio se dimensiona en `prepare()`. No espera ni hace E/S. |
| 3 | `routed_audio_source::next_block()` | Libera el bloque anterior con un store atómico, escanea los bloques preasignados y reclama uno con compare-exchange; si no hay bloque, selecciona micrófono o silencio. | No llama al mutex de la playlist ni al decodificador. El escaneo está limitado al tamaño configurado del ring. |
| 4 | `audio_pipeline::process()` | Ejecuta las etapas en orden y copia entre etapas cuando hace falta. | `scratchpad_` se redimensiona en `prepare()`. El callback solo usa spans, memoria existente y `memcpy`. |
| 5 | `input_tap::process()` | Copia el bloque de entrada al buffer A y deja pasar la señal. | `block_` se asigna en `on_prepare()`. En proceso solo copia hasta el tamaño preparado. |
| 6 | `smoothed_hum_filter::process()` → `hum_filter::process()` | Procesa los dos estados de filtro y mezcla cambios de coeficientes y bypass con ramps. Al detectar revisión, recalcula un máximo fijo de armónicos (hasta `HUM_FILTER_HARMONICS`). | Ambos vectores scratch y las secciones están dimensionados/preparados fuera del callback. No hay FFTW, lock, E/S ni reserva/liberación. El recálculo usa trabajo acotado y estado fijo. |
| 7 | `smoothed_equalizer::process()` → `equalizer::process()` → `filter_bank::process()` → `cascade`/`biquad` | Procesa dos curvas EQ, aplica ganancias de las 10 bandas y mezcla transiciones. Las ramas y secciones tienen cardinalidad fija tras `prepare()`. | Buffers scratch, arena SIMD, ramas y coeficientes se dimensionan en configuración/preparación. El recorrido por ramas/secciones y el troceado del bloque son finitos; el callback no redimensiona contenedores ni crea planes. Al tomar una revisión, la conversión de dB a peso usa `std::pow` para un máximo de 10 ganancias y actualiza slots atómicos; ese trabajo es finito y no hace mutex ni E/S. |
| 8 | `smoothed_volume::process()` → `volume<float>::process()` | Procesa dos ganancias preparadas y mezcla el cambio de ganancia o bypass muestra a muestra. | Scratch preasignado; al tomar una revisión se convierte el dB con `std::pow` y se actualiza la ganancia atómica. El recorrido por bloque son multiplicaciones; no hay locks, E/S ni FFTW. |
| 9 | `smoothed_delay::process()` → `delay_line<float>::process()` | Procesa dos líneas con historial circular, mezcla configuración y suaviza bypass. | Cada historial se dimensiona en `prepare()` a partir de la Fs y el retardo máximo. El proceso solo recorre muestras y memoria existente; no cambia el tamaño del historial. |
| 10 | `output_tap::process()` → `frame_queue::push()` | Deja pasar B y copia A y B completos a la cola SPSC, o descarta el bloque completo si no cabe. | La cola se reserva en `output_tap::on_prepare()`. `push()` usa índices atómicos, `memcpy` y un único store de publicación; no bloquea ni asigna. El contador de descartes también es atómico. |

## Preparación fuera del callback

`audio_engine::initialize()` consulta Fs y tamaño de bloque al backend, luego
llama a `source::prepare()` y `pipeline::prepare()` antes de `audio_engine::start()`.
Ahí se dimensionan silencio, buffers de taps, scratchpads de etapas, historiales
del retardo y la cola `{A, B}`. Las etapas usan la Fs recibida; esta auditoría no
presupone una frecuencia fija.

La decodificación de archivos corre en `audio_file_reader::worker_loop()`. Ese
hilo abre/lee/cierra archivos, opera la playlist con mutex y prepara el
resampler. `next_block()` del callback solo reclama bloques ya decodificados
mediante estados atómicos. Por tanto, los locks y la E/S observados en el lector
no están en la ruta de callback.

El hilo de instrumentos consume la cola y llama a `push()`/`render()` de los
instrumentos; sus transformadas FFTW pertenecen a ese hilo, no al de audio. La
GUI envía ajustes por atomics/enlaces y tampoco participa en el callback.

## Resultado de la revisión

En el recorrido descrito no se encontraron reservas ni liberaciones de memoria,
mutex, E/S ni creación/destrucción de planes FFTW dentro del callback de audio.
Los cambios de parámetros cruzan mediante valores atómicos y las etapas aplican
transiciones con ramps/crossfades en el callback. La cola transporta A y B como
un bloque indivisible, manteniendo su alineación temporal.

La conclusión cubre el código de aplicación y DSP recorrido; no certifica el
comportamiento interno del servidor de audio ni el cumplimiento temporal en una
máquina concreta. Esas verificaciones requieren ejecución con el dispositivo y
servidores del entorno de entrega.
