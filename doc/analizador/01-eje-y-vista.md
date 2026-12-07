# Eje de frecuencia y vista

[← Índice](README.md)

**Requisitos:** FR-12 (vista y eje), base de NFR-9 a NFR-11. **Clase:**
`dsp::frequency_grid`
([`include/dsp/frequency_grid.h`](../../include/dsp/frequency_grid.h)).
**Reutilizada por:** el espectrograma (M4).

## Los P puntos

El usuario elige la vista [F1, F2] ⊆ [0, Fs/2], con un ancho de al menos
20 Hz, y el eje lineal o logarítmico; con eje logarítmico F1 ≥ 10 Hz. Los P
puntos (P es el ancho de la pantalla en píxeles) quedan uniformemente
espaciados **en la escala del eje** e incluyen F1 y F2:

$$
s(f) = \begin{cases} f & \text{eje lineal} \\ \ln f & \text{eje logarítmico} \end{cases}
\qquad
f_k = s^{-1}\!\left(s(F_1) + k\,\frac{s(F_2) - s(F_1)}{P - 1}\right),\quad k = 0,\dots,P-1
$$

Todo el cálculo se hace en la coordenada s: la única diferencia entre los
dos ejes está en `to_axis_scale()` y `from_axis_scale()`. La pantalla usa
las mismas funciones para ubicar cada punto (ver la
[interfaz gráfica](06-interfaz-grafica.md)).

## Celdas y separación local

Cada punto representa una **celda**: desde el punto medio con su vecino
izquierdo hasta el punto medio con el derecho, medido en la escala del eje
(aritmético en lineal, geométrico en logarítmico). En los extremos la celda
se extiende media separación hacia afuera y se recorta a [0, Fs/2].

La **separación local** δ de un punto es la distancia entre sus vecinos
dividida entre 2. Con eje lineal es la misma en todos los puntos; con eje
logarítmico crece con la frecuencia, δ ≈ f·ln(F2/F1)/(P−1). La resolución
objetivo de NFR-9 se define a partir de δ (ver
[resolución y reacción](04-resolucion-y-reaccion.md)).

Que cada punto represente una celda, y no solo una frecuencia, es la base
del método: el valor mostrado es el **máximo dentro de la celda** (ver el
[método de evaluación](03-metodo-de-evaluacion.md)).

## Límites de la vista

`dsp::sanitize()` convierte cualquier vista pedida en la vista válida más
cercana: recorta F1 y F2 a [0 (o 10 Hz), Fs/2], ensancha a 20 Hz alrededor
de su centro una vista más angosta, y corrige valores no finitos. El
instrumento la aplica al construir la rejilla y la GUI la aplica antes de
mostrar F1 y F2, así que lo que se ve es exactamente lo que se calcula
(FR-12: "la vista nunca sale de los límites permitidos").

## Preguntas para la defensa

- **¿Por qué los puntos son uniformes en ln f con eje logarítmico?** Porque
  FR-12 lo pide ("uniformemente espaciados en la escala elegida") y así cada
  década ocupa el mismo ancho de pantalla.
- **¿Qué es una celda y para qué sirve?** El intervalo de frecuencias que
  representa un píxel. Mostrar el máximo de la celda evita perder un tono
  que cae entre dos puntos.
- **¿Por qué δ es local?** Con eje logarítmico los puntos se separan más en
  las frecuencias altas, así que la resolución que tiene sentido exigir
  depende de la frecuencia.
- **¿Quién garantiza que la vista sea válida?** Una sola función,
  `dsp::sanitize()`, que usan tanto el instrumento como la GUI.
