# Producción de cuadros

[← Índice](README.md)

**Requisitos:** FR-11, NFR-1, NFR-15, NFR-16. **Clase:**
`instruments::mib_spectrum_analyzer`
([`include/instruments/mib_spectrum_analyzer.h`](../../include/instruments/mib_spectrum_analyzer.h)).
**Decisiones:** [#26 en
`analizador-metodo.md`](../design/analizador-metodo.md#decisiones-de-la-producción-de-cuadros-26).

## La interfaz

El analizador implementa la interfaz `instruments::spectrum_analyzer`, que
es síncrona y no segura entre hilos: el hilo de los instrumentos
(`app::instrument_worker`) la llama, nunca el hilo de audio (NFR-1).

| Operación | Qué hace |
|---|---|
| `prepare(Fs)` | Valida Fs, reserva un `dsp::sample_history` por canal con `history_length(Fs)` muestras y construye el estimador |
| `configure(ajustes)` | Guarda los ajustes; si cambian la vista, P o el eje, reconstruye la rejilla, la ventana y el estimador (planes de FFTW incluidos) |
| `push(a, b)` | Solo copia las muestras al historial de cada canal; no reserva memoria ni calcula nada |
| `render(cuadro)` | Calcula como máximo un cuadro; devuelve si es nuevo |

## Cuándo hay un cuadro nuevo

Cada muestra tiene un índice absoluto desde `prepare()`. Un cuadro termina
siempre en el **último múltiplo del avance**:

$$
\text{fin} = \left\lfloor \frac{\text{muestras recibidas}}{\text{avance}} \right\rfloor \cdot \text{avance}
$$

y `render()` entrega uno nuevo si `fin` avanzó desde el último cuadro
entregado, o si cambiaron los ajustes. Como el fin no depende de cómo
llegaron las muestras, el programa de evaluación (que llama `push()` con
bloques de cualquier tamaño) y la aplicación ven exactamente los mismos
cuadros, que son los del estudio de NFR-15 y NFR-16.

## Mientras se llena el historial

Lo anterior a la primera muestra cuenta como cero: el primer cuadro sale con
el primer avance, aunque la ventana todavía no esté llena. Así se midió
NFR-15 en el estudio (la señal era cero antes de aparecer el tono), y un
tono que aparece en t = 0 cumple el mismo límite. Sin esto, con una ventana
de 1,75 s el primer cuadro saldría a los 1,75 s y NFR-15 fallaría en la
vista de 20 Hz (límite de 1,6 s).

## Qué calcula cada cuadro

Para cada canal que pide la cantidad (X para entrada, Y para salida, los dos
para ambos), `compute_channel()` copia las N muestras que terminan en `fin`,
calcula la rejilla fina con el estimador y reduce con `cell_peaks()`. El
cuadro lleva, en cada punto de la vista, la frecuencia del punto y la
magnitud lineal calibrada; con ambos, X va en `points` y Y en
`output_points`, en los mismos puntos.

## Lo que agregó M3

Al cerrar M2, con la cantidad H el analizador no entregaba cuadros, los
modos de disparo normal y único se comportaban como inactivo, `rearm()` no
hacía nada y la fase valía 0 con `phase_valid = false`. M3 agregó el disparo,
la fase referida al instante de disparo y H = Y/X con promediado de
espectros cruzados, sobre los valores complejos que el estimador ya
entregaba: ver [Fase y respuesta en frecuencia](../fase-respuesta/README.md).

## Preguntas para la defensa

- **¿Por qué `push()` no calcula?** Para no gastar CPU en cuadros que nadie
  pide, y para que el costo de cada llamada sea solo una copia.
- **¿Por qué el cuadro termina en un múltiplo del avance y no en la última
  muestra?** Para que el resultado no dependa del tamaño de los bloques;
  así las pruebas son reproducibles y coinciden con la evaluación.
- **¿Qué pasa al cambiar la vista?** Se reconstruye el estimador en el hilo
  de los instrumentos, se conserva el historial y el siguiente `render()`
  entrega de inmediato un cuadro con la vista nueva.
- **¿Qué se ve en el primer segundo?** Cuadros desde el primer avance,
  calculados con ceros en la parte de la ventana anterior a la señal.
