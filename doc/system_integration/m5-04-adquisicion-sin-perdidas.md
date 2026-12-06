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

No se han ejecutado todavía las corridas prolongadas de esta matriz. Los campos
de resultados permanecen vacíos para que se completen con mediciones reales.

### Comprobación de automatización del entorno (2026-12-05)

La sesión tiene PipeWire disponible, con `clock.rate = 48000`, `clock.quantum =
1024` y `clock.force-quantum = 0`. Ya había una instancia de
`builddir/pds_spec --pipewire` ejecutándose desde las 20:02:26. La instantánea
de `pw-top` mostró sus dos nodos con `QUANT = 0`, `RATE = 0` y `ERR = 0`; esto
indica que esa instantánea no registra actividad de audio y no constituye una
corrida válida ni demuestra que no hubo pérdidas. No se alteró el quantum ni se
interfirió con esa instancia. `jackd` y `qjackctl` no están instalados en este
entorno, por lo que no se puede ejecutar aquí la matriz completa PipeWire/JACK.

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

Completar con valores de la barra al inicio y al final. `Δ perdidas` y `Δ xrun`
son final menos inicial. En PipeWire, anotar el delta de `ERR`; `n/d` significa
que no hubo contador disponible, no que el resultado fue cero.

| Servidor | Fs negociada | Bloque negociado | Duración | A/B inicio → final | Δ perdidas | Xrun/ERR inicio → final | Trazas A/B alineadas | Resultado / notas |
| --- | ---: | ---: | ---: | --- | ---: | --- | --- | --- |
| PipeWire | pendiente | 128 | 2 min | pendiente | pendiente | pendiente | pendiente | pendiente |
| PipeWire | pendiente | 256 | 2 min | pendiente | pendiente | pendiente | pendiente | pendiente |
| PipeWire | pendiente | 512 | 2 min | pendiente | pendiente | pendiente | pendiente | pendiente |
| JACK | pendiente | 128 | 2 min | pendiente | pendiente | pendiente | pendiente | pendiente |
| JACK | pendiente | 256 | 2 min | pendiente | pendiente | pendiente | pendiente | pendiente |
| JACK | pendiente | 512 | 2 min | pendiente | pendiente | pendiente | pendiente | pendiente |

## Criterio para cerrar M5-04

Las seis corridas deben completar dos minutos con `Δ perdidas = 0`, el contador
de xrun/ERR sin incremento y las trazas A/B sin separación ni deriva. Adjuntar
la Fs, el tamaño real y los valores inicial/final; si falla una fila, repetirla
después de identificar la causa y conservar la fila fallida en las notas.

**Estado actual: protocolo e instrumentación preparados; mediciones manuales
pendientes.** No se afirma que la aceptación de NFR-2 esté verificada hasta
llenar la tabla con la prueba en el equipo de audio.
