# Osciloscopio (M1)

Documentación del osciloscopio del grupo: qué hace cada pieza, por qué está
hecha así y cómo se conecta con la interfaz gráfica. Está pensada para leerse
sin conocer el código de antemano y para preparar el área de osciloscopio de
la defensa.

> Las referencias a código indican archivo y líneas a la fecha de este
> documento. Si las líneas se mueven, busque por el nombre de la función.

## Índice

1. [Flujo entre la GUI y los hilos](01-flujo-gui-y-hilos.md): cómo llega una
   muestra del micrófono a la pantalla y cómo llega un clic al instrumento,
   sin mutex.
2. [Historial de muestras](02-historial.md): el búfer circular de 10 s.
3. [Disparo](03-disparo.md): histéresis, suavizado, interpolación del cruce y
   memoria de eventos.
4. [Traza](04-traza.md): mínimo y máximo por pixel e interpolación sinc.
5. [Cuadro y modos de disparo](05-cuadro-y-modos.md): geometría de la
   pantalla, modos inactivo, automático, normal y único, y modo detenido.
6. [Autoescala](06-autoescala.md): secuencia 1-2-5 y elección de escalas.
7. [Interfaz gráfica](07-interfaz-grafica.md): pantalla, controles y panel.
8. [Pruebas y resultados](08-pruebas-y-resultados.md): cómo se verifica cada
   requisito y los valores medidos.

## Qué hace el osciloscopio

Muestra en pantalla las señales de los canales **A** (entrada, antes de la
ruta del Proyecto 1) y **B** (salida de la ruta). La señal llega como
**muestras**: números tomados cada `1/Fs` segundos. La muestra número `n` se
tomó en el instante `t = n / Fs`.

Cada cierto tiempo el osciloscopio arma un **cuadro**: dos poligonales
(una por canal) con puntos `(tiempo, valor)` listos para dibujar. Para que la
imagen quede quieta, el cuadro se ubica alrededor de un **instante de
disparo**: el momento en que la señal cruza un nivel en la dirección elegida.

## Las piezas

```mermaid
flowchart LR
  subgraph dsp["dsp/ (reutilizables, sin Qt)"]
    H[sample_history]
    T[adaptive_trigger<br/>trigger_detector<br/>excursion_tracker<br/>moving_average]
    R[refine_crossing]
    B[bin_extrema]
    S[windowed_sinc_interpolator]
    Q[scale_sequence]
  end
  subgraph inst["instruments/ (sin Qt ni hilos)"]
    O[mib_oscilloscope]
    ST[scope_trigger]
    TB[scope_trace_builder]
    AS[scope_autoscaler]
  end
  subgraph app["app/ (hilos)"]
    W[instrument_worker]
    L[scope_link<br/>triple_buffer]
  end
  subgraph gui["gui/ (Qt)"]
    P[scope_panel]
    V[scope_view]
    C[scope_controls]
  end
  O --> H & ST & TB & AS
  ST --> T
  O --> R
  TB --> B & S
  AS --> Q
  W --> O
  W <--> L
  L <--> P
  P --> V & C
```

- **`dsp/`**: algoritmos genéricos. El analizador y el espectrograma
  reutilizan varios (historial, disparo, refinamiento del cruce, máximo por
  pixel, secuencia 1-2-5).
- **`instruments/`**: el osciloscopio propiamente dicho. No usa Qt ni crea
  hilos (CON-3); el arnés del profesor lo usa directamente por su interfaz.
- **`app/`**: el hilo que alimenta a los instrumentos y el enlace sin mutex
  con la GUI.
- **`gui/`**: los widgets de Qt.

## Un cuadro, de principio a fin

1. El hilo de audio copia cada bloque de A y B en la cola `frame_queue`
   (M0).
2. El hilo de instrumentos saca las muestras y llama a
   `mib_oscilloscope::push()`, que las guarda en el historial y busca
   disparos en el canal fuente.
3. El mismo hilo llama a `render()`: según el modo elige el instante de
   referencia, refina el cruce y construye la traza de cada canal visible.
4. El cuadro se publica en el enlace (`scope_link`).
5. La GUI, 30 veces por segundo, toma el cuadro más reciente y lo dibuja
   con las escalas elegidas.

El detalle de cada paso está en las páginas del índice.
