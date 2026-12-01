# Traza

[← Índice](README.md)

**Requisitos:** FR-10 (al menos un vértice por cada uno de los P puntos),
NFR-4 (fidelidad con pocas muestras), NFR-5 (eventos breves).
**Clase principal:** `instruments::scope_trace_builder`
([`src/instruments/scope_trace_builder.cpp`](../../src/instruments/scope_trace_builder.cpp)).

La pantalla abarca **N = 10 · (s/div) · Fs** muestras y tiene **P** puntos
(su ancho en pixeles). Según cuál sea mayor se usa un método distinto
([`build()`, líneas 62–77](../../src/instruments/scope_trace_builder.cpp#L62-L77)):

```mermaid
flowchart TD
  A{"¿N ≥ P?"} -->|sí: muchas muestras por pixel| B["mínimo y máximo por pixel<br/>(dsp::bin_extrema)"]
  A -->|no: pocas muestras por pixel| C["P puntos con interpolación sinc<br/>+ cada muestra como vértice"]
```

Ejemplo a 48 kHz con P = 1000: a 100 ms/div hay 48 000 muestras (48 por
pixel) → mín/máx; a 1 ms/div hay 480 → sinc.

## Muchas muestras por pixel: mínimo y máximo

**El problema de tomar una muestra por pixel.** Con 48 muestras por pixel,
tomar una de cada 48 (decimar) solo ve un pulso de una muestra si justo cae
en la elegida: probabilidad 1/48. Es aliasing de la imagen.

**La solución.** Cada pixel aporta el **mínimo y el máximo de todas** sus
muestras. Ninguna muestra se pierde y el pulso aparece con su altura completa
(NFR-5).

**Bordes fraccionarios.** El pixel `k` cubre las posiciones
`[e_k, e_{k+1})` con **e_k = inicio + k · ancho** y toma las muestras de
**⌈e_k⌉ a ⌈e_{k+1}⌉ − 1**. Como dos pixeles vecinos comparten borde, **cada
muestra cae en exactamente un pixel**
([`include/dsp/bin_extrema.h`, líneas 82–116](../../include/dsp/bin_extrema.h#L82-L116)):

```cpp
const double edge = first + static_cast<double>(k + 1) * width;
const auto end = static_cast<std::int64_t>(std::ceil(edge));
for (std::int64_t n = lo; n < hi; ++n) { /* actualiza mín y máx */ }
begin = end;  // el siguiente pixel empieza donde terminó este
```

Cada borde se calcula como `inicio + k·ancho` y no sumando el ancho una y
otra vez, para que el redondeo no se acumule.

**Orden de los dos vértices.** Cada uno se pone en el instante de su propia
muestra, el que ocurrió primero va primero
([`build_extrema()`, líneas 120–143](../../src/instruments/scope_trace_builder.cpp#L120-L143)).
Así la traza tiene tiempo no decreciente, como exige la interfaz.

## Pocas muestras por pixel: interpolación sinc

**El problema de unir con rectas.** Una senoidal de 0,4·Fs tiene 2,5 muestras
por periodo; uniéndolas con rectas se ve un zigzag con error mayor al 10 %.
NFR-4 pide menos de 1 %.

**El teorema de muestreo.** Si la señal no tiene componentes sobre Fs/2, se
recupera exactamente entre muestras con

  **x(t) = Σₙ x[n] · sinc(t − n)**, con **sinc(u) = sin(πu)/(πu)** y `t` en muestras

Cada muestra aporta una "campana" centrada en ella. `sinc` vale 1 en 0 y 0 en
los demás enteros, por eso la curva pasa por las muestras.

**Truncar con una ventana.** La suma es infinita; se usan solo las **2K = 32**
muestras más cercanas, y la sinc se multiplica por una **ventana de Kaiser**
que la apaga suavemente (cortarla de golpe agregaría ondulaciones):

  **h(t) = sinc(t) · I₀(β·√(1 − (t/K)²)) / I₀(β)**, con **K = 16** y **β = 8**

`I₀` es la función de Bessel modificada, calculada con su serie
`I₀(x) = Σₖ ((x/2)ᵏ / k!)²`
([`bessel_i0()`, líneas 45–57](../../src/dsp/windowed_sinc_interpolator.cpp#L45-L57)).

**Por qué K = 16 y β = 8.** Se midió el error a 0,4·Fs: con K = 8 era 2,2 %
(no cumple); con K = 16 y β = 8 es **0,011 %**, unas 100 veces bajo el
límite, con solo 32 multiplicaciones por punto.

**Tabla precalculada.** Calcular `sin()` y la Bessel por cada coeficiente
sería lento. `h` se tabula en 512 fracciones por muestra y se interpola entre
dos filas vecinas. Cada fila se normaliza para que sume 1, así una señal
constante sale exactamente constante
([constructor, líneas 101–127](../../src/dsp/windowed_sinc_interpolator.cpp#L101-L127);
[`interpolate()`, `windowed_sinc_interpolator.h` líneas 111–140](../../include/dsp/windowed_sinc_interpolator.h#L111-L140)).

**Las muestras también son vértices.** Un pulso de una muestra no es de banda
limitada: entre muestras la sinc lo muestra más bajo (a 0,3 muestras de
distancia vale 0,86 de su altura). Por eso, además de los P puntos, **cada
muestra en pantalla es un vértice** con su valor exacto. Las dos listas se
mezclan en orden (como en *merge sort*)
([`build_interpolated()`, líneas 181–225](../../src/instruments/scope_trace_builder.cpp#L181-L225)).
En una señal de banda limitada el valor de la muestra **es** el de la señal
continua, así que NFR-4 no se afecta y se cumple NFR-5 en todas las escalas.

**Bordes del historial.** Solo se interpolan puntos con todas las muestras
del kernel disponibles; donde no hay señal no se inventa traza.

## Tiempos de la traza

La interfaz mide el tiempo desde el instante de referencia. Una posición `p`
(en muestras absolutas) es **t = (p − referencia) / Fs** segundos.
