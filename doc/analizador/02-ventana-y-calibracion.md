# Ventana y calibración

[← Índice](README.md)

**Requisitos:** FR-13 (magnitud calibrada), NFR-9, NFR-10, NFR-12.
**Clase:** `dsp::analysis_window`
([`include/dsp/analysis_window.h`](../../include/dsp/analysis_window.h)).
**Evidencia:** [`analizador-metodo.md`, secciones 1.1 y
1.2](../design/analizador-metodo.md#11-ventana).

## La DTFT de una señal ventaneada

El analizador solo ve las últimas N muestras. Tomarlas equivale a
multiplicar la señal por una ventana w[n] de duración T = N/Fs, y en
frecuencia a convolucionar el espectro con la transformada de la ventana.
Para una senoidal x[n] = A·cos(2π f₀ n/Fs + φ):

$$
X_w(f) = \sum_{n=0}^{N-1} w[n]\,x[n]\,e^{-j2\pi f n/F_s}
= \frac{A}{2}\,e^{j\varphi}\,W(f - f_0) + \frac{A}{2}\,e^{-j\varphi}\,W(f + f_0)
$$

con W(f) = Σ w[n]·e^{−j2πfn/Fs}. Cada tono aparece como una copia de W
centrada en su frecuencia: un **lóbulo principal**, cuyo ancho fija la
resolución, y **lóbulos laterales**, que derraman energía hacia el resto del
espectro (*leakage*) y fijan el rango dinámico. El segundo término es la
imagen en −f₀, que importa en las frecuencias bajas.

## Por qué Blackman

$$
w[n] = 0{,}42 - 0{,}5\cos\frac{2\pi n}{N-1} + 0{,}08\cos\frac{4\pi n}{N-1}
$$

Tiene un lóbulo principal de 6 bins de ancho entre ceros (6/T en Hz) y
lóbulos laterales de −58 dB que caen 18 dB por octava. Los tres requisitos
tiran en sentidos opuestos:

- **NFR-12** pide ver un tono 60 dB más débil con ±1 dB a 10 ΔFr del fuerte:
  el derrame del fuerte tiene que quedar unos 19 dB por debajo del débil,
  cerca de −79 dB. Hamming (−43 dB de lóbulo lateral, caída lenta) no
  llega.
- **NFR-9** pide una ventana larga: cuanto más ancho el lóbulo principal,
  más larga tiene que ser la ventana para separar dos tonos.
- **NFR-15** pide una ventana corta, para reaccionar a tiempo.

El estudio comparó seis ventanas con los tres criterios; Blackman cumple los
tres con un margen de 26 dB en NFR-12, casi el doble que Hann, con la misma
sencillez (tres cosenos). La tabla completa está en la
[sección 1.1 del estudio](../design/analizador-metodo.md#11-ventana).

## El factor c = 3,5

Dos tonos iguales separados ΔF se ven como dos máximos con una caída de al
menos 3 dB entre ellos (NFR-9) si la ventana dura lo suficiente:

$$
\Delta F \ge \frac{c}{T} \quad\Longleftrightarrow\quad T \ge \frac{c}{\Delta F}
$$

Es el compromiso entre resolución en frecuencia y en tiempo: el producto
ΔF·T no puede bajar de un mínimo que depende de la ventana. Para Blackman,
exigiendo la caída para **cualquier fase relativa** entre los tonos, el
mínimo es c ≈ 2,80. El máximo que permite NFR-15 es c ≈ 4,27. Se eligió
**c = 3,5**, cerca del centro: con c = 3,0 la caída falla en algunos casos de
vistas anchas, porque se mide sobre puntos discretos y con el máximo por
celda ([sección 1.2 del
estudio](../design/analizador-metodo.md#12-factor-c-y-duración-mínima)).
En el código, `analysis_window::RESOLUTION_FACTOR` y las funciones
`resolution_of(T) = c/T` y `duration_for(ΔF) = c/ΔF` son la única fuente de
esa relación.

## T mínima de 62,5 ms

Con vistas anchas c/ΔFr daría ventanas de unos 36 ms. Un tono de 20 Hz
tiene entonces su imagen en −20 Hz dentro del lóbulo principal, y su
amplitud cambia según la fase hasta en 4 dB. NFR-10 pide ±0,5 dB desde
20 Hz; con 62,5 ms el error queda en 0,16 dB
([sección 1.2](../design/analizador-metodo.md#t-mínima--625-ms)). Por eso
T = max(c/ΔFr, 62,5 ms).

## Calibración: 2/Σw

En la frecuencia del tono, W(0) = Σ w[n], la **ganancia coherente** de la
ventana. De la ecuación de arriba, el pico vale (A/2)·Σw. Para que se
muestre A (FR-13) cada valor se multiplica por

$$
\frac{2}{\sum_{n} w[n]}
$$

(`analysis_window::amplitude_scale()`). Para Blackman Σw ≈ 0,42·N. La suma
se hace en `double` sobre los mismos coeficientes `float` que se aplican a
la señal, para que la calibración corresponda exactamente a la ventana
usada. El estimador aplica la calibración, así que quien recibe los valores
no puede olvidarla.

## Preguntas para la defensa

- **¿Qué es el derrame espectral y cómo lo controla la ventana?** La
  energía de un tono que aparece lejos de su frecuencia por los lóbulos
  laterales de W(f). Una ventana con lóbulos más bajos, como Blackman,
  derrama menos a costa de un lóbulo principal más ancho.
- **¿Por qué no Hann, que resuelve con una ventana más corta?** Cumple, pero
  con solo 14 dB de margen en NFR-12 contra 26 dB de Blackman.
- **¿De dónde sale c = 3,5?** De exigir la caída de 3 dB con cualquier fase
  (mínimo 2,80), dejar margen por la medición sobre puntos discretos, y no
  pasar del máximo de NFR-15 (4,27).
- **¿Por qué se multiplica por 2/Σw?** Σw es la ganancia de la ventana en la
  frecuencia del tono, y el 2 recupera la mitad de la amplitud que queda en
  la frecuencia negativa.
- **¿Por qué una T mínima?** Para que la imagen en −f de un tono de 20 Hz
  no altere su amplitud (NFR-10).
