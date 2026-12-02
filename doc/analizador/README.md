# Analizador de espectro (M2)

Documentación del analizador de espectro del grupo: qué hace cada pieza, por
qué está hecha así según la teoría del curso y cómo se conecta con la
interfaz gráfica. Está pensada para leerse sin conocer el código de antemano
y para preparar el área de analizador de la defensa.

El registro del estudio que llevó a cada decisión, con las alternativas que
se descartaron y todas las mediciones, está en
[`doc/design/analizador-metodo.md`](../design/analizador-metodo.md). Estas
páginas explican el diseño final y enlazan esas cifras en lugar de
copiarlas; solo la [página de resultados](07-pruebas-y-resultados.md) reúne
las cifras de aceptación y de costo.

## Índice

1. [Eje de frecuencia y vista](01-eje-y-vista.md): los P puntos, las celdas
   y los límites de FR-12.
2. [Ventana y calibración](02-ventana-y-calibracion.md): por qué Blackman,
   de dónde sale c = 3,5 y por qué la magnitud se multiplica por 2/Σw.
3. [Método de evaluación](03-metodo-de-evaluacion.md): máximo por celda,
   FFT con relleno de ceros, chirp-z y el método híbrido.
4. [Resolución, ventana y tiempo de reacción](04-resolucion-y-reaccion.md):
   la relación entre ΔFr, T, el avance y NFR-9, NFR-15 y NFR-16.
5. [Producción de cuadros](05-produccion-de-cuadros.md): historial, avance,
   reconfiguración y qué queda para M3.
6. [Interfaz gráfica](06-interfaz-grafica.md): pantalla, controles, enlace
   con el hilo de los instrumentos, autoescala y navegación.
7. [Pruebas y resultados](07-pruebas-y-resultados.md): cómo se verifica
   cada requisito, los valores medidos y cómo reproducirlos.

Cada página termina con preguntas probables de la defensa y una respuesta
corta.

## Qué hace el analizador

Muestra la magnitud del espectro del canal **A** (X(ω), la entrada de la
ruta del Proyecto 1), del canal **B** (Y(ω), su salida) o de ambos, en P
frecuencias de una **vista** [F1, F2] que el usuario elige, con eje lineal o
logarítmico (FR-11, FR-12). La magnitud está calibrada: una senoidal de
amplitud A se muestra como A, o 20·log10(A) dBFS (FR-13).

Cada **cuadro** es el espectro de las últimas N muestras de cada canal,
multiplicadas por una ventana de Blackman. N se elige para que dos tonos
separados ΔFr se vean separados (NFR-9) y el espectro reaccione a tiempo
cuando aparece un tono (NFR-15). Se produce un cuadro nuevo cada
min(50 ms, T/4) de señal (NFR-16).

## Las piezas

```mermaid
flowchart LR
  subgraph dsp["dsp/ (reutilizables, sin Qt)"]
    G[frequency_grid<br/>eje y celdas]
    W[analysis_window<br/>Blackman y 2/Σw]
    P[evaluation_plan<br/>bins y tramos]
    C[chirp_z<br/>Bluestein]
    F[real_fft<br/>fft_size]
    E[spectrum_estimator<br/>rejilla fina]
    K[cell_peaks<br/>máximo por celda]
    H[sample_history<br/>de M1]
  end
  subgraph inst["instruments/ (sin Qt ni hilos)"]
    A[mib_spectrum_analyzer]
    T[spectrum_analyzer_policy<br/>ΔFr, T, N, avance]
  end
  subgraph app["app/ (hilos, sin Qt)"]
    WK[instrument_worker]
    L[instrument_link<br/>spectrum_link]
    M[magnitude_scale<br/>frequency_navigation]
  end
  subgraph gui["ui/ (Qt)"]
    PN[spectrum_panel]
    V[spectrum_view]
    CT[controles]
  end
  G --> P --> E
  W --> E
  C --> E
  F --> E
  E --> K
  T --> A
  H --> A
  E --> A
  K --> A
  A --> WK
  WK <--> L
  L <--> PN
  PN --> V
  PN --> CT
  M --> PN
```

## Mapa del código

Lo que conviene leer antes de la defensa, en este orden:

| Archivo | Qué hace | Qué mirar |
|---|---|---|
| `include/dsp/frequency_grid.h` | P puntos, celdas y separación local de la vista; límites de FR-12 | `sanitize()`, `frequency_grid::edges()` |
| `include/dsp/analysis_window.h` | Ventana de Blackman, ganancia coherente y relación ΔF·T | `amplitude_scale()`, `RESOLUTION_FACTOR`, `duration_for()` |
| `include/instruments/spectrum_analyzer_policy.h` | ΔFr, T, N y avance de una vista | `timing_for()`, `history_length()` |
| `include/dsp/evaluation_plan.h` | Qué bins de la FFT y qué tramos de chirp-z cubren cada celda | constructor de `evaluation_plan` |
| `include/dsp/chirp_z.h` | Transformada chirp-z por el algoritmo de Bluestein | constructor (núcleo) y `compute()` |
| `include/dsp/spectrum_estimator.h` | DTFT calibrada en la rejilla fina | `compute()` |
| `include/dsp/cell_peaks.h` | Valor de mayor magnitud de cada celda | `cell_peaks()` |
| `include/instruments/mib_spectrum_analyzer.h` | El instrumento: historial, avance, cuadros | `render()`, `compute_channel()` |
| `include/app/instrument_link.h` | Ajustes y cuadros entre la GUI y el hilo, sin mutex | toda la clase (es corta) |
| `include/app/magnitude_scale.h` | Escala en dB o lineal y autoescala | `magnitude_fraction()`, `autoscale()` |
| `include/app/frequency_navigation.h` | Posición en pantalla, ampliar, reducir, desplazar | `zoom()`, `pan()` |
| `include/ui/spectrum_panel.h` | Pestaña: une pantalla, controles e instrumento | `apply()` |
| `tests/test_spectrum_analyzer.cpp` | Pruebas de aceptación por la interfaz | una prueba por requisito |

Las referencias son a nombres de funciones y no a números de línea, que
cambian con cada modificación.
