# M5-06 — Integración con fuentes y frecuencias de muestreo

<!--
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: automatizar y registrar la matriz cuantitativa de fuente, backend
  y frecuencia de muestreo del issue #50 sin inferir resultados ausentes.

Modificación: registrar la comprobación de variables de entorno de PipeWire.
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: determinar si la Fs del grafo también cambia la Fs de DSP de la app.
-->

## Alcance de la corrida

El 2026-12-05 se ejecutó el runner de la matriz con 15 s por celda. Para
micrófono se omitió `--files`; para archivo se generó una señal PCM mono de
1 kHz y se pasó con `--files`. La carga de un archivo activa el modo de archivo
en la fuente de la aplicación. El runner valida el código de salida, la Fs y el
bloque que informa el logger de captura, el avance de muestras procesadas, los
deltas de pérdidas/xruns y, para PipeWire, el contador `ERR` de `pw-top`.

Resultados detallados, CSV de captura y logs por celda están en
[`results/m5-06-48k/`](results/m5-06-48k/),
[`results/m5-06-pipewire-other-rates/`](results/m5-06-pipewire-other-rates/),
[`results/m5-06-pipewire-96k/`](results/m5-06-pipewire-96k/) y
[`results/m5-06-jack-native/`](results/m5-06-jack-native/).

## Resultados medidos

| Servidor/backend | Fuente | Fs solicitada → negociada | Muestras procesadas en 15 s | Δ pérdidas | Δ xrun / `pw-top ERR` | Resultado |
|---|---|---:|---:|---:|---:|---|
| PipeWire | Micrófono | 48 → 48 kHz | 700 416 | 0 | n/d / 0 | Cumple |
| PipeWire | Archivo 1 kHz | 48 → 48 kHz | 695 296 | 0 | n/d / 0 | Cumple |
| JACK API vía `pw-jack` sobre PipeWire | Micrófono | 48 → 48 kHz | 681 984 | 0 | 0 / 0 | Cumple para backend JACK con servidor PipeWire |
| JACK API vía `pw-jack` sobre PipeWire | Archivo 1 kHz | 48 → 48 kHz | 684 032 | 0 | 0 / 0 | Cumple para backend JACK con servidor PipeWire |
| PipeWire | Micrófono | 44,1 → 48 kHz | 699 392 | 0 | n/d / 0 | No cumple la Fs solicitada |
| PipeWire | Archivo 1 kHz | 44,1 → 48 kHz | 694 272 | 0 | n/d / 0 | No cumple la Fs solicitada |
| PipeWire | Micrófono | 96 → 48 kHz | 709 632 | 0 | n/d / 0 | No cumple la Fs solicitada |
| PipeWire | Archivo 1 kHz | 96 → 48 kHz | 704 512 | 0 | n/d / 0 | No cumple la Fs solicitada |
| JACK nativo | Micrófono y archivo, cada Fs solicitada | No iniciado | — | — | — | No disponible: JACK no está ejecutándose |

Las cuatro celdas a 48 kHz pasaron con código de salida 0 y bloque de 1024
frames. En las corridas a 44,1 y 96 kHz, la aplicación también procesó muestras
sin pérdidas y `pw-top ERR` permaneció en cero, pero el logger confirmó que el
backend seguía entregando 48 kHz. Se marcaron como fallidas para esas Fs, no
como aprobadas por el hecho de que la app permaneciera activa.

Las seis celdas directas de JACK no iniciaron: el cliente reportó “jack server
is not running or cannot be started”. `jackd` no está instalado en este
entorno. Las dos celdas JACK de la tabla usan la capa `pw-jack` y el servidor
PipeWire; no constituyen una prueba de JACK nativo.

## Restricciones observadas

PipeWire informa actualmente `clock.allowed-rates = [ 48000 ]`. También se
intentó habilitar temporalmente 44,1/48/96 kHz y forzar 44,1 kHz; el backend
detuvo la aplicación al detectar una renegociación de bloque que esta versión
no soporta. Se restauraron los metadatos originales: `clock.allowed-rates =
[ 48000 ]`, `clock.force-rate = 0` y `clock.force-quantum = 0` (quantum
automático, 1024 frames observado).

Además, la implementación actual de PipeWire inicializa `sample_rate_` en
48 000 Hz ([`pipewire_backend.h`](../../include/backends/pipewire_backend.h))
y solicita ese formato al servidor. Por ello, cambiar solamente la tasa global
de PipeWire no hace que esta app pruebe su ruta a 44,1 o 96 kHz; el logger
confirma que sigue usando 48 kHz. El runner intencionalmente no cambia el
backend ni informa la tasa pedida como si fuera la tasa efectiva.

PipeWire documenta [`PIPEWIRE_RATE` como sugerencia y
`PIPEWIRE_QUANTUM=frames/Fs` como selector de Fs/quantum del grafo](https://docs.pipewire.org/page_man_pipewire_1.html).
Probé `PIPEWIRE_QUANTUM=1024/44100` con `--pipewire` tras habilitar
temporalmente 44,1 kHz: la captura seguía registrando Fs 48 kHz y un bloque
inicial de 1080 frames; al cambiar luego el tamaño del bloque, el backend
detuvo la app. Se restauraron las tasas permitidas, Fs y quantum. Este
selector de entorno cambia el grafo del servidor, no sustituye el formato que
esta app ofrece en su stream, así que no sirve para aprobar la DSP a 44,1 kHz.

Por tanto, la matriz requerida completa no se puede aprobar en este equipo:
faltan un servidor PipeWire configurado para 44,1 y 96 kHz y un servidor JACK
nativo. Aunque el runner ejecuta cada fuente y verifica la Fs real, no cambia
ni reinicia servidores de audio. La prueba con archivo cuantifica la
adquisición, no la amplitud de la señal a la salida física; la prueba de
micrófono tampoco certifica el nivel acústico del micrófono.

## Repetición

Desde la raíz del repositorio, con el servidor ya configurado en la Fs que se
quiere probar y sin otra instancia de `pds_spec`:

```sh
meson compile -C builddir pds_spec
python3 scripts/m5_06_integracion.py \
  --sample-rates 48000 --backends pipewire,jack --jack-via-pw \
  --duration 15 --output-dir doc/system_integration/results/m5-06-48k
```

Para JACK nativo, iniciar `jackd`/QjackCtl y omitir `--jack-via-pw`. Repetir
con `--sample-rates 44100` y `--sample-rates 96000` después de configurar el
servidor en cada tasa y contar con un backend que negocie esa Fs; usar un
directorio de salida distinto por corrida para conservar los CSV. En esta
versión, PipeWire seguirá solicitando 48 kHz y el runner marcará el desajuste.
El código de salida del runner es 0 solo si pasan todas las celdas pedidas.

## Secuencia propuesta para la demostración

1. Iniciar la app y mostrar la Fs/bloque negociados y los contadores de
   pérdidas/xruns.
2. Seleccionar un archivo de tono conocido; verificar avance de cuadros y
   comparar A con B con las etapas deshabilitadas.
3. Habilitar una etapa del canal B y mostrar el cambio en osciloscopio,
   analizador y espectrograma.
4. Cambiar a micrófono y confirmar que A y B siguen activos y alineados.
5. Mostrar brevemente la secuencia reproducible con PipeWire y JACK, indicando
   la Fs configurada en cada servidor.

La secuencia está escrita, pero la demostración presencial con micrófono y
JACK nativo no se pudo ensayar en este entorno.

## Estado del criterio

Automatización y resultados cuantitativos preparados; integración aprobada a
48 kHz con PipeWire y con backend JACK vía PipeWire. **El criterio completo de
#50 queda pendiente** de medir ambas fuentes en 44,1/48/96 kHz con PipeWire y
JACK nativo, y de ensayar la demostración en vivo.
