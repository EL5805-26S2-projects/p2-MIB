# Fase y respuesta en frecuencia (M3)

Documentación del disparo del analizador, de la fase de X(ω) y Y(ω) referida
al instante de disparo, de la respuesta en frecuencia H(ω) de la ruta y de
la respuesta teórica del ecualizador: qué hace cada pieza, por qué está
hecha así según la teoría del curso y cómo se ve en la interfaz gráfica.
Está pensada para leerse sin conocer el código de antemano y para preparar
el área de fase y respuesta en frecuencia de la defensa.

Las decisiones se tomaron midiendo alternativas con prototipos y con las
pruebas de aceptación; cada página muestra las cifras que llevaron a la
elección. La [página de resultados](06-pruebas-y-resultados.md) reúne las
cifras de aceptación.

## Índice

1. [Disparo del analizador](01-disparo.md): reutilizar el disparo del
   osciloscopio, la compuerta de cuadros y los modos inactivo, normal y
   único (FR-15).
2. [Fase referida al disparo](02-fase-referida-al-disparo.md): por qué no
   basta corregir desde el inicio de la ventana, la referencia al centro y
   la frecuencia refinada (FR-14, NFR-13).
3. [Respuesta en frecuencia H(ω)](03-respuesta-en-frecuencia.md): Sxy/Sxx,
   la ventana propia de 0,5 s, cuántas ventanas se promedian y H con
   disparo (FR-11, NFR-14).
4. [Respuesta teórica del ecualizador](04-respuesta-teorica.md): el mismo
   código para el filtro y la teoría, y la comparación con H medida
   (gráfica 3 del informe).
5. [Interfaz gráfica](05-interfaz-grafica.md): gráfica de fase, blanqueo,
   unidades de H y controles de disparo.
6. [Pruebas y resultados](06-pruebas-y-resultados.md): cómo se verifica
   cada requisito, los valores medidos y cómo reproducirlos.

Cada página termina con preguntas probables de la defensa y una respuesta
corta.

## Qué agrega M3 al analizador

- **Disparo (FR-15):** con el disparador en modo normal o único, cada
  cuadro se calcula solo con muestras posteriores a un cruce del nivel en
  el canal fuente; en modo único se conserva el primer cuadro hasta
  "Rearmar".
- **Fase de X y Y (FR-14, NFR-13):** con disparo, cada punto lleva la fase
  de la senoidal en el instante de disparo, expresada como coseno y en
  (−180°, 180°]. Sin disparo la fase no significa nada y la GUI la oculta.
- **H(ω) = Y/X (FR-11, NFR-14):** la respuesta en frecuencia de la ruta del
  Proyecto 1, en magnitud y fase, con o sin disparo.
- **Respuesta teórica del ecualizador:** para comparar con la medida y
  construir la gráfica 3 del informe.

## Las piezas

```mermaid
flowchart LR
  subgraph dsp["dsp/ (reutilizables, sin Qt)"]
    AT[adaptive_trigger<br/>de M1]
    CR[refine_crossing<br/>de M1]
    TP[trigger_phases<br/>fase en el disparo]
    CP[cell_peaks<br/>con índices]
    CS[cross_spectrum_average<br/>Sxy y Sxx]
    ED[equalizer_design<br/>bandas y H teórica]
    EQ[equalizer<br/>del P1]
  end
  subgraph inst["instruments/ (sin Qt ni hilos)"]
    ST[scope_trigger<br/>de M1]
    FG[spectrum_frame_gate<br/>modos y ventanas]
    RE[response_estimator<br/>H promediada]
    A[mib_spectrum_analyzer]
  end
  subgraph app["app/ (sin Qt)"]
    PD[phase_display<br/>reglas de la fase]
  end
  subgraph gui["ui/ (Qt)"]
    PV[spectrum_phase_view]
    TC[spectrum_trigger_controls]
    TF[trigger_condition_form<br/>compartido con M1]
  end
  AT --> ST --> FG --> A
  CR --> A
  CP --> TP --> A
  CS --> RE --> A
  ED --> EQ
  A --> PV
  PD --> PV
  TF --> TC
```

## Mapa del código

Lo que conviene leer antes de la defensa, en este orden:

| Archivo | Qué hace | Qué mirar |
|---|---|---|
| `include/instruments/spectrum_frame_gate.h` | Modos de disparo y elección de la ventana posterior al cruce | `next()`, `choose()` |
| `include/instruments/scope_trigger.h` | Eventos de disparo con histéresis adaptativa (M1) | `latest_until()`, `first_between()` |
| `include/dsp/trigger_phase.h` | Fase de cada punto en el instante de disparo | `trigger_phases()`, `refined_frequency()` |
| `include/dsp/cross_spectrum_average.h` | Promedio de Sxy y Sxx, y H = Sxy/Sxx | `add()`, `response()` |
| `include/instruments/response_estimator.h` | Ventana de H, puesta al día y evaluación en la vista | `catch_up()`, `fill()`, `settled()` |
| `include/instruments/spectrum_analyzer_policy.h` | Ventana mínima y memoria de H | `response_timing_for()`, `MIN_RESPONSE_WINDOW_SECONDS` |
| `include/instruments/mib_spectrum_analyzer.h` | El instrumento: cuadros disparados, fase y H | `render_triggered()`, `render_triggered_response()`, `refined_trigger()` |
| `include/dsp/equalizer_design.h` | Diseño de las bandas y H teórica del ecualizador | `band_sos()`, `response()` |
| `include/app/phase_display.h` | Cuándo y cómo se dibuja la fase | `phase_shown()`, `phase_runs()` |
| `include/ui/spectrum_phase_view.h` | Gráfica de fase | `paintEvent()` |
| `tests/test_spectrum_phase.cpp`, `tests/test_spectrum_response.cpp` | Aceptación de NFR-13 y NFR-14 por la interfaz | `PhaseAtTheTriggerInstant`, `KnownSystemsWithinTolerance` |

Las referencias son a nombres de funciones y no a números de línea, que
cambian con cada modificación.
