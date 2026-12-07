# Método de evaluación

[← Índice](README.md)

**Requisitos:** NFR-9, NFR-10, NFR-11, NFR-12. **Clases:**
`dsp::evaluation_plan`, `dsp::chirp_z`, `dsp::real_fft`,
`dsp::spectrum_estimator`, `dsp::cell_peaks`. **Evidencia:**
[`analizador-metodo.md`, sección
1.3](../design/analizador-metodo.md#13-método-de-evaluación-y-sobremuestreo)
y las decisiones de #25.

## El problema: P puntos no bastan

Evaluar la DTFT solo en los P puntos de la vista pierde los tonos que caen
entre dos puntos: si la ventana resuelve más fino que la separación entre
puntos, el lóbulo principal puede caer entero entre ellos. En el estudio,
ese método falló NFR-10 en uno de cada cinco casos, con errores de decenas
de dB.

La solución es la misma idea del mínimo y máximo por píxel del osciloscopio:
evaluar la DTFT en una **rejilla fina**, más densa que los puntos, y mostrar
en cada punto el **máximo de la rejilla fina dentro de su celda**. La
pérdida por caer entre muestras (*scalloping*) queda acotada por lo fina que
sea la rejilla.

## Dos maneras de obtener la rejilla fina

### FFT con relleno de ceros

Una FFT de L ≥ N puntos de la señal ventaneada, completada con ceros, da la
DTFT muestreada cada Fs/L:

$$
X_w\!\left(k\,\frac{F_s}{L}\right) = \sum_{n=0}^{N-1} w[n]\,x[n]\,e^{-j2\pi kn/L}
$$

El relleno no agrega información ni resolución (eso lo fija T), solo
muestrea más fino la misma DTFT. Con **Z = 4** (L ≥ 4N) la separación es un
cuarto del bin natural, y el peor error de amplitud de Blackman queda en
0,07 dB, contra 0,5 dB que permite NFR-10. Su costo es una sola FFT,
independiente de la vista. El problema aparece en vistas angostas: las
celdas son más angostas que un bin y muchas quedan sin ningún valor propio,
así que la FFT sola falla NFR-11.

### Transformada chirp-z (Bluestein)

Evalúa la DTFT en M frecuencias equiespaciadas arbitrarias, f_k = f₀ + k·Δf,
sin pasar por toda la banda. Con la identidad
nk = (n² + k² − (k − n)²)/2, la suma se convierte en una convolución:

$$
X(f_k) = e^{-j\pi \frac{\Delta f}{F_s} k^2}
\sum_{n=0}^{N-1}\left[x_w[n]\,e^{-j2\pi \frac{f_0}{F_s} n}\,e^{-j\pi \frac{\Delta f}{F_s} n^2}\right]
e^{\,j\pi \frac{\Delta f}{F_s} (k-n)^2}
$$

La convolución se calcula con FFT de tamaño ≥ N + M − 1. `dsp::chirp_z`
prepara en el constructor los chirps y la FFT del núcleo, y en cada cuadro
hace una FFT directa, un producto y una FFT inversa. Es exacta en cualquier
vista, pero en la parte alta de un eje logarítmico M llega a cientos de
miles de puntos y el costo se dispara.

## El método híbrido

`dsp::evaluation_plan` decide, para cada celda:

- si tiene al menos un bin de la FFT con relleno, usa los bins (**celda
  ancha**);
- si es más angosta que un bin, o no le cae ninguno, la cubre la chirp-z
  (**celda angosta**). Cada grupo de celdas angostas contiguas se cubre con
  un solo tramo de chirp-z, con un paso estrictamente menor que la celda más
  angosta del grupo; así ninguna celda queda vacía. En eje logarítmico suele
  haber un solo tramo, en las frecuencias bajas.

`dsp::spectrum_estimator` aplica la ventana y la calibración, calcula la
FFT (si alguna celda la usa) y los tramos de chirp-z, y entrega los valores
**complejos** de toda la rejilla fina con la misma referencia de fase. Luego
`dsp::cell_peaks` toma, en cada celda, el valor de mayor magnitud. Separar
las dos etapas permite que M3 calcule la fase y la respuesta H = Y/X sobre
la rejilla fina sin tocar el estimador.

Los tamaños de FFT son los menores con factores 2, 3, 5 y 7 (`dsp::fft_size`,
`dsp::real_fft_size`), que FFTW calcula rápido. Los planes se crean con
`FFTW_ESTIMATE` al configurar, nunca en cada cuadro: con `FFTW_MEASURE`,
cambiar la vista detendría el hilo hasta 18 s para ahorrar cerca de 1 ms por
cuadro ([decisión 6 de
#25](../design/analizador-metodo.md#6-planificación-de-fftw)).

El estudio midió la exactitud y el costo de la FFT sola, la chirp-z sola y
el híbrido. Solo el híbrido cumple todo con un costo razonable en todas las
vistas ([tablas de la sección
1.3](../design/analizador-metodo.md#por-qué-el-híbrido)).

## Preguntas para la defensa

- **¿El relleno de ceros mejora la resolución?** No. La resolución la fija
  la duración de la ventana; el relleno solo muestrea más fino la misma
  DTFT y reduce el *scalloping*.
- **¿Por qué no basta la FFT con relleno?** En vistas angostas las celdas
  son más angostas que un bin, y el máximo cae en la celda del bin y no en
  la del tono (falla NFR-11).
- **¿Por qué no usar solo la chirp-z?** En eje logarítmico tendría que
  evaluar cientos de miles de puntos en las frecuencias altas, donde los
  bins de la FFT ya alcanzan.
- **¿Cómo funciona la chirp-z?** Reescribe nk con la identidad de
  Bluestein, lo que convierte la DTFT en una convolución con un chirp que
  se calcula con FFT de tamaño ≥ N + M − 1.
- **¿Por qué Z = 4 y no 2?** Con Z = 2 el error de amplitud sube a 0,27 dB
  y más celdas pasan a la chirp-z, que en eje logarítmico sale más caro.
- **¿Por qué complejos y no magnitudes?** Para que M3 pueda calcular la
  fase y H = Y/X con la misma rejilla.
