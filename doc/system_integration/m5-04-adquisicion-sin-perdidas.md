# M5-04 (#48): prueba de adquisición sin pérdidas

<!--
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: preparar el registro reproducible de pérdidas y xruns para la
  prueba manual con distintos tamaños de bloque y servidores de audio.

Modificación: anotar la disponibilidad y la instantánea observada al intentar
  automatizar las corridas sin atribuirle resultados de prueba.
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: responder si M5-04 se puede medir de forma automática en este
  entorno sin alterar una instancia de audio ya activa.

Modificación: agregar el logger CSV y registrar corridas PipeWire y JACK API
  puenteado sobre PipeWire tras liberar la instancia previa.
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: automatizar la medición temporal y conservar resultados reales.
-->

## Instrumentación disponible

La barra inferior de la ventana muestra cada 100 ms:

```text
A/B: <muestras entregadas al hilo de instrumentos> | perdidas: <muestras descartadas> | xruns: <contador o n/d>
```

`perdidas` viene de `acquisition::frame_queue::dropped_frames()`. La cola
acepta o descarta cada bloque `{A, B}` completo: nunca guarda solo uno de los
canales. JACK y ALSA exponen el contador de xruns acumulado desde el inicio.
PipeWire no lo expone mediante la interfaz del backend, por eso la GUI muestra
`xruns: n/d` en ese servidor; en ese caso se registra también el contador `ERR`
de `pw-top` para los nodos de `pds_spec`.

### Comprobación y corridas (2026-12-05)

La inspección inicial encontró una instancia de `builddir/pds_spec --pipewire`
que impedía variar el quantum sin interferir con ella. Tras cerrarla se
ejecutaron cuatro corridas automatizadas. Cada corrida usó `builddir/pds_spec`
con `QT_QPA_PLATFORM=offscreen`, un archivo PCM silencioso de 135 s y el logger
CSV cada 100 ms. Esto ejercitó la adquisición y la cola, pero no permitió
validar visualmente las trazas A/B. `pw-top` se consultó al inicio y cerca del
final de cada corrida PipeWire; todos los nodos observados reportaron `ERR=0`.

La interfaz JACK de esta máquina solo pudo probarse con `pw-jack`, que conecta
el backend JACK de la aplicación al servidor PipeWire. Esa fila prueba el
backend JACK, pero no equivale a un servidor JACK nativo. `jackd`/`qjackctl` no
están instalados, así que las corridas con JACK nativo siguen pendientes.

El log opcional se genera con `--capture-log ruta.csv`; cada fila contiene Fs,
bloque negociado, tiempo monotónico, cuadros procesados, muestras descartadas
y contadores del backend. `--capture-duration N` termina la aplicación
ordenadamente después de N segundos. Ambos se toman/ejecutan fuera del callback.
Comando representativo de la corrida q=128:

```bash
QT_QPA_PLATFORM=offscreen ./builddir/pds_spec --pipewire \
  --client p2_m5_04_capture --files /tmp/m5-04-silence.wav \
  --capture-log /tmp/pipewire-q128.csv --capture-duration 125
```

Para q=256 y q=512 se cambió `clock.force-quantum` y el nombre del CSV. La
corrida del backend JACK puenteado usó `pw-jack` delante de `pds_spec --jack`.

## Procedimiento

1. Compilar la aplicación: `ninja -C builddir pds_spec`.
2. Usar un archivo de audio continuo como fuente, con la ruta absoluta. Así se
   repite la misma señal en todas las corridas. En **Controles de audio**, dejar
   `Microphone` deseleccionado / `Audio File` seleccionado, deshabilitar filtro
   de red, ecualizador y delay, y dejar `Enable Volume` activo en `0 dB`. Con
   esta ruta A y B deben superponerse en el osciloscopio.
3. Para cada fila de la matriz, iniciar el servidor con la Fs y el tamaño
   indicados, cerrar cualquier instancia previa de `pds_spec` y arrancar:

   ```bash
   ./builddir/pds_spec --pipewire --files /ruta/absoluta/senal.wav
   # o
   ./builddir/pds_spec --jack --files /ruta/absoluta/senal.wav
   ```

4. Confirmar en la barra superior la Fs y el tamaño de bloque negociados.
   Dejar los tres instrumentos activos durante **2 minutos**. Registrar al
   principio y al final los valores de `A/B`, `perdidas` y `xruns`. En PipeWire,
   anotar también el `ERR` inicial/final de los nodos de `pds_spec` en `pw-top`.
5. Durante toda la corrida, observar el osciloscopio: con las etapas como en el
   paso 2, las trazas A y B deben quedar superpuestas y no separarse o derivar
   con el tiempo. Confirmar que el contador A/B avanza. Si `perdidas` aumenta,
   o aumenta el contador xrun/ERR, marcar esa fila como fallida.
6. Para PipeWire, cerrar `pds_spec` antes de cambiar quantum. Desde otra
   terminal, fijar el tamaño y comprobarlo luego en la barra superior:

   ```bash
   pw-metadata -n settings 0 clock.force-quantum 128
   pw-metadata -n settings 0 clock.force-quantum 256
   pw-metadata -n settings 0 clock.force-quantum 512
   ```

   Al terminar todas las corridas PipeWire, restaurar el valor automático:

   ```bash
   pw-metadata -n settings 0 clock.force-quantum 0
   ```

7. Para JACK, configurar **Frames/Period** en QjackCtl a 128, 256 y 512 antes
   de cada corrida. Reiniciar el servidor si QjackCtl lo requiere. Confirmar el
   tamaño negociado en la ventana: no registrar una fila si no coincide.
8. Cerrar la aplicación entre filas para reiniciar los contadores. Guardar el
   archivo usado, versión/commit, Fs, tamaño negociado y valores observados.

`pw-top` está disponible en el entorno de desarrollo y su salida incluye la
columna `ERR`. Si una versión/configuración no muestra allí los nodos de
`pds_spec`, dejar esa observación en resultados; no inferir xruns de un contador
que no sea visible.

## Registro de corridas

`Δ procesadas`, `Δ perdidas` y `Δ xrun` son final menos inicial del CSV. Para
PipeWire el backend no expone xruns (`counts_xruns=0`); `ERR` es la instantánea
de `pw-top` al inicio/final. Los cuatro CSV completos están en
[`results/`](results/).

| Backend / servidor | Fs | Bloque | Duración observada | Procesadas inicio → final (delta) | Δ perdidas | Xrun / ERR | A/B visual | Resultado |
| --- | ---: | ---: | ---: | --- | ---: | --- | --- | --- |
| PipeWire | 48 kHz | 128 | 125.0 s | 5,632 → 6,005,504 (5,999,872) | 0 | n/d; ERR 0 → 0 (2 nodos) | No inspeccionado; offscreen/silencio | Contadores sin pérdidas |
| PipeWire | 48 kHz | 256 | 124.8 s | 5,888 → 5,997,056 (5,991,168) | 0 | n/d; ERR 0 → 0 (2 nodos) | No inspeccionado; offscreen/silencio | Contadores sin pérdidas |
| PipeWire | 48 kHz | 512 | 124.6 s | 6,144 → 5,988,864 (5,982,720) | 0 | n/d; ERR 0 → 0 (2 nodos) | No inspeccionado; offscreen/silencio | Contadores sin pérdidas |
| JACK API vía `pw-jack` / PipeWire | 48 kHz | 256 | 125.3 s | 12,288 → 6,027,776 (6,015,488) | 0 | backend 0 → 0; `pw-top` ERR 0 | No inspeccionado; offscreen/silencio | Backend JACK sin xruns observados; servidor es PipeWire |
| JACK nativo | pendiente | 128 | pendiente | pendiente | pendiente | pendiente | pendiente | `jackd` ausente |
| JACK nativo | pendiente | 256 | pendiente | pendiente | pendiente | pendiente | pendiente | `jackd` ausente |
| JACK nativo | pendiente | 512 | pendiente | pendiente | pendiente | pendiente | pendiente | `jackd` ausente |

En las cuatro corridas, `pds_spec` salió con código 0 y el CSV indicó el tamaño
de bloque esperado. La cola informó cero muestras descartadas. Para el backend
PipeWire, `pw-top` dio `ERR=0` en ambas instantáneas; en la fila JACK puenteada,
el contador de xruns del backend JACK permaneció en cero. Antes de terminar se
restauró `clock.force-quantum=0`; PipeWire quedó en 48 kHz y quantum automático
1024.

También pasaron bajo ASan/UBSan 14 pruebas enfocadas: `CaptureStatusLogTest.*`,
`CaptureTapsTest.*` y `FrameQueueTest.*`. Estas validan que las muestras A/B
quedan emparejadas y que la cola descarta bloques completos.

## Criterio para cerrar M5-04

Las tres corridas PipeWire y la corrida JACK puenteada completaron más de dos
minutos de adquisición con cero pérdidas. La matriz de servidor aún no cubre
JACK nativo y la alineación visual A/B queda pendiente. Las pruebas unitarias
de taps/cola verifican el emparejamiento de muestras, pero no sustituyen esa
observación en la interfaz con una señal no silenciosa.

**Estado: adquisición automatizada verificada para PipeWire en 128/256/512 y
para el backend JACK vía puente PipeWire en 256; aceptación completa pendiente
de JACK nativo y observación visual A/B con señal no silenciosa.**
