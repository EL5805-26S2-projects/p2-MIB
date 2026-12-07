# Tiempo real e integración — Milestone 5

<!--
Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: resumir la arquitectura de hilos/colas, las garantías de NFR-1,
  la alineación A/B y la evidencia cuantitativa de M5-03 a M5-06.
-->

## Resumen

El callback de audio ejecuta la fuente y la ruta DSP de B, captura A y B como
pares y publica los pares en una cola SPSC preasignada. Un hilo de instrumentos
consume esa cola y es el único que llama a los tres instrumentos. La GUI
intercambia ajustes y cuadros con ese hilo mediante enlaces lock-free basados
en búferes triples y banderas atómicas. La lectura/decodificación de archivos
ocurre en su propio worker y no en el callback.

La auditoría estática del callback no encontró reservas/liberaciones, mutex,
E/S ni gestión de planes FFTW en la ruta de tiempo real. Las mediciones de
adquisición y cuadros complementan esa revisión, pero no sustituyen una prueba
de plazo máximo de callback ni una certificación del servidor/dispositivo.

## Hilos, colas e intercambio de datos

```mermaid
sequenceDiagram
    participant S as Servidor de audio
    participant A as Hilo de audio / callback
    participant D as Worker lector de archivos
    participant F as Fuente enrutada / ring buffer
    participant Q as frame_queue SPSC de pares A/B
    participant I as instrument_worker
    participant L as Enlaces de instrumentos
    participant G as Hilo GUI Qt

    D->>F: bloques ya decodificados (buffers preasignados)
    S->>A: bloque de entrada de hardware
    A->>F: next_block(hardware)
    F->>A: bloque de micrófono, archivo o silencio
    A->>A: captura canal A
    A->>A: procesa la ruta B y captura su salida
    A->>Q: push del bloque completo {A, B}
    Q->>I: pop de muestras emparejadas
    I->>I: configura, alimenta y renderiza instrumentos
    I->>L: publica cuadros completos
    G->>L: publica ajustes / órdenes
    L->>I: worker consume ajustes / órdenes
    G->>L: toma el cuadro más reciente
    L->>G: cuadro estable para dibujar
    G->>A: publica parámetros atómicos de la ruta B
    A->>A: toma parámetros y suaviza el cambio
```

| Hilo | Responsabilidad | Comunicación y límites |
|---|---|---|
| Audio del backend | Producir un bloque por periodo, ejecutar fuente y pipeline, obtener A/B y enviarlos a adquisición. | No espera a los otros hilos. La cola usa índices atómicos y memoria reservada antes de iniciar el stream. |
| Lector de archivos | Abrir, decodificar y cerrar archivos; alimentar el ring buffer de la fuente. | La E/S y el mutex de playlist están en este worker, fuera del callback. El callback solo reclama bloques listos mediante estados atómicos. |
| `instrument_worker` | Preparar instrumentos, consumir A/B, aplicar ajustes, llamar a `push()`/`render()` y publicar cuadros. | Es el único hilo que invoca interfaces de instrumentos. Sus buffers de trabajo se construyen antes del ciclo de procesamiento. |
| GUI Qt | Atender controles, enviar cambios, tomar cuadros y dibujar instrumentos. | La GUI nunca llama directamente a un instrumento. Los cuadros se leen desde su slot privado después de intercambiar el búfer. |

La inicialización negocia Fs y tamaño de bloque con el backend. Antes de
`engine->start()`, se preparan fuente, pipeline, etapas DSP, cola e instrumentos
con la Fs disponible. La ruta A/B conserva el orden documentado por la
aplicación: tap A → filtro de red → ecualizador → volumen → retardo → tap B.

## Cómo se cumple NFR-1

| Parte ejecutada por el callback | Garantía aplicada |
|---|---|
| Selección de micrófono/archivo/pausa | Lee indicadores atómicos y devuelve datos de hardware, bloques ya decodificados o silencio preasignado. No abre archivos ni espera al lector. |
| Pipeline y etapas de B | Scratchpads, historial de retardo, filtros y buffers se dimensionan durante `prepare()`. El callback procesa memoria existente; cambios de coeficientes y bypass se suavizan con ramps/crossfades. |
| Captura de A/B y `frame_queue::push()` | Copia bloques a almacenamiento ya reservado y actualiza índices/contadores atómicos. Inserta el par completo o descarta el bloque completo; no usa mutex ni asigna. |
| FFTW e instrumentos | No se ejecutan en el callback. La preparación y el render de instrumentos ocurren en `instrument_worker`, separado del hilo de audio. |
| Archivo de audio | Decodificación, E/S y mutex de playlist pertenecen al worker lector. Solo los bloques preparados cruzan al callback por el ring buffer. |
| GUI, logs y estado | Qt, CSV, temporizadores y consultas de estado viven fuera del callback. |

El recálculo de parámetros que puede ocurrir al consumir una revisión está
acotado por el tamaño fijo de las etapas; no crea planes FFTW, toma mutex ni
hace E/S. El detalle función por función está en
[`auditoria-tiempo-real-m5-03.md`](auditoria-tiempo-real-m5-03.md).

## Alineación temporal de A y B

Un frame de adquisición es el par `{a[n], b[n]}` correspondiente al mismo
instante. `output_tap` entrega ambos canales juntos a `frame_queue::push()`.
La cola SPSC acepta el bloque completo o lo rechaza entero: nunca publica solo
A o solo B. Si la cola está llena aumenta `dropped_frames`; no se desplaza un
canal respecto al otro. El worker extrae ambos spans con el mismo número de
muestras y los entrega a los tres instrumentos.

Cada enlace publica cuadros mediante tres slots: el instrumento escribe uno,
lo entrega con un intercambio atómico y la GUI lee un slot distinto. Así una
actualización lenta de pantalla puede saltarse cuadros antiguos, pero no leer
un cuadro mientras se está escribiendo ni mezclar dos cuadros. El mecanismo
prioriza el cuadro completo más reciente, no garantiza que la GUI dibuje cada
cuadro producido.

## Resultados de M5-03 a M5-05

### M5-03 / issue #47 — auditoría del hilo de audio

Revisión estática de callback, fuente, etapas de B, taps y publicación a la
cola. No se encontraron asignaciones/liberaciones, mutex, E/S o creación y
destrucción de planes FFTW en el recorrido. Se identificó preparación previa
de buffers y el worker separado para decodificación. Esta conclusión cubre el
código revisado; no es una medición de duración del callback.

### M5-04 / issue #48 — adquisición y pérdida de muestras

| Backend/servidor | Fs | Quantum | Duración | Δ procesadas | Δ perdidas | Xrun / `ERR` |
|---|---:|---:|---:|---:|---:|---|
| PipeWire | 48 kHz | 128 | 125,0 s | 5 999 872 | 0 | n/d; `ERR` 0 → 0 |
| PipeWire | 48 kHz | 256 | 124,8 s | 5 991 168 | 0 | n/d; `ERR` 0 → 0 |
| PipeWire | 48 kHz | 512 | 124,6 s | 5 982 720 | 0 | n/d; `ERR` 0 → 0 |
| JACK API vía `pw-jack` sobre PipeWire | 48 kHz | 256 | 125,3 s | 6 015 488 | 0 | backend 0 → 0; `ERR` 0 |

Las corridas usaron `pds_spec` offscreen y archivo PCM silencioso: cuantifican
la adquisición/cola, no inspección visual o nivel de micrófono. No había
servidor JACK nativo disponible. El backend PipeWire no expone contador de
xruns; se registró `ERR` de `pw-top`. Ver
[`m5-04-adquisicion-sin-perdidas.md`](m5-04-adquisicion-sin-perdidas.md) y
sus CSV en [`results/`](results/).

### M5-05 / issue #49 — tasa de refresco de cuadros

El medidor ejecutó los tres instrumentos durante 65 s a 48 kHz con una señal
sintética continua de 1 kHz. Descartó 3 s iniciales y evaluó 62 bins de un
segundo. Contó `update_frame()` exitosos desde cada enlace, al sondeo de 33 ms
usado por las vistas:

| Instrumento | Requerido | Mínimo | Promedio | Máximo |
|---|---:|---:|---:|---:|
| Osciloscopio | 20 FPS | 31 | 31,29 | 33 |
| Analizador | 10 FPS | 31 | 31,29 | 33 |
| Espectrograma | 20 FPS | 31 | 31,29 | 33 |

No hubo bloques rechazados. Bajo ASan/UBSan, los mínimos fueron 31, 31 y
30 FPS respectivamente, también dentro del criterio. Es una medida de cuadros
recibidos por el enlace al ritmo de sondeo de la GUI, no de tiempo de repintado
del sistema de ventanas. Detalle y CSV: [`m5-05-tasa-refresco.md`](m5-05-tasa-refresco.md).

## Integración adicional de M5-06 / issue #50

El runner añadió medición de fuente, Fs informada por la aplicación, progreso,
pérdidas y xruns/`pw-top ERR`. A 48 kHz pasaron PipeWire y el backend JACK vía
`pw-jack`, ambos con micrófono y archivo, en corridas de 15 s. Las cuatro
registraron cero pérdidas; PipeWire `ERR` fue cero y JACK reportó cero xruns.

Las peticiones de 44,1 y 96 kHz con PipeWire siguieron reportando 48 kHz. La
implementación PipeWire actual fija esa tasa; forzar tasa/quantum del grafo no
cambió la Fs DSP de la app y activó una renegociación de bloque no soportada.
JACK nativo no pudo arrancar por falta de servidor. Por ello #50 queda parcial:
faltan las Fs efectivas de 44,1/96 kHz con ambos servidores y el ensayo
presencial de la demo. Resultados y limitaciones en
[`m5-06-integracion-frecuencias.md`](m5-06-integracion-frecuencias.md).

## Límites de la evidencia

- La auditoría de NFR-1 es estática; no mide peor caso ni deadline del callback.
- Las corridas de #48 y #49 no equivalen a escuchar/observar el equipo en vivo.
- `pw-top ERR` es la evidencia de underruns PipeWire disponible en este
  entorno; la interfaz muestra `xruns: n/d` para ese backend.
- A/B queda alineado por construcción en la cola por pares y por el uso de los
  mismos bloques de instrumento. La corrida silenciosa de #48 no verificó
  visualmente la fase; la demo con una señal real debe confirmar la
  presentación.
- La tasa de refresco registrada corresponde a recepción por enlaces, no a
  pintura medida por el compositor.
- El resultado M5-06 no aprueba tasas que el backend no negoció ni afirma una
  validación con servidor JACK nativo.
