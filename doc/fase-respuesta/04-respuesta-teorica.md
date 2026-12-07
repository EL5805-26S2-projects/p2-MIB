# Respuesta teórica del ecualizador

[← Índice](README.md)

**Requisitos:** NFR-14, sección 4 del enunciado (gráfica 3). **Módulo:**
`dsp::equalizer_design`
([`include/dsp/equalizer_design.h`](../../include/dsp/equalizer_design.h)).
**Issue:** #35.

## Para qué sirve

La gráfica 3 del informe muestra la magnitud y la fase de H medidas con el
ecualizador en una configuración no plana, **superpuestas a la respuesta
calculada a partir de sus coeficientes**. `equalizer_design::response()`
calcula esa respuesta en los puntos que se le den, por ejemplo los de la
vista del analizador.

## El ecualizador es un banco en paralelo

El ecualizador del Proyecto 1 no es una cascada: suma la señal original y
diez extractores pasabanda, cada uno pesado por la desviación de su ganancia
respecto de la unidad:

$$
H(z) = 1 + \sum_{b=0}^{9} (A_b - 1)\,BP_b(z), \qquad A_b = 10^{g_b/20}
$$

Cada BP_b es un pasabanda RBJ con Q = 4,5, normalizado para que su ganancia
en el centro f_b sea exactamente 1:

$$
\alpha = \frac{\sin\omega_b}{2Q}, \quad
BP_b(z) = \frac{\alpha\,(1 - z^{-2})/(1+\alpha)}
{1 - \dfrac{2\cos\omega_b}{1+\alpha}\,z^{-1} + \dfrac{1-\alpha}{1+\alpha}\,z^{-2}},
\quad \omega_b = 2\pi f_b / F_s
$$

Consecuencias que se ven en la gráfica:

- **Con todas las bandas en 0 dB**, cada A_b − 1 es exactamente 0 y H = 1:
  la ruta es una copia exacta de la entrada.
- **Una banda en +20 dB** da exactamente 20 dB en su centro (A − 1 = 9 y
  BP = 1, en fase).
- Las bandas por encima de 0,45 Fs no filtran (a 32 kHz se descarta la de
  16 kHz).

## El mismo código para el filtro y la teoría

`biquad` no permite leer sus coeficientes (y no se le agregan métodos), y el
prototipo de `cascade` es fijo, así que no se pueden leer del filtro en
ejecución. Copiar las fórmulas en otra función duplicaría el diseño: si
alguien cambiara Q, la teoría dejaría de coincidir con el filtro.

Por eso el diseño de las bandas vive en `dsp::equalizer_design`:
`band_sos()` (la fila SOS de cada banda), `band_fits()` (si cabe bajo
0,45 Fs) y `branch_weight()` (A − 1). El ecualizador carga sus filtros con
esas funciones, y `response()` evalúa H con las mismas. Se comprobó que los
coeficientes quedaron idénticos bit a bit a los de antes del traslado (561
valores comparados: diez bandas en ocho Fs y los pesos de −20 a +20 dB).

## El filtro real frente a la teoría

La respuesta al impulso del ecualizador real (ganancias ±6 y ±12 dB
alternadas), transformada en 50 frecuencias, coincide con la teoría salvo
en graves:

| Fs | Bajo 100 Hz | 100–500 Hz | Desde 500 Hz |
|---|---|---|---|
| 44,1 kHz | 0,045 dB, 0,48° | 0,002 dB, 0,04° | 0,0001 dB |
| 48 kHz | 0,109 dB, 1,28° | 0,005 dB, 0,05° | 0,0001 dB |
| 96 kHz | 0,176 dB, 1,37° | 0,014 dB, 0,12° | 0,0006 dB |

La diferencia viene de que el ecualizador calcula en `float`, y las bandas
de 31,5 y 63 Hz con Q = 4,5 tienen sus polos muy cerca del círculo unitario
(más cerca cuanto mayor es Fs), donde el redondeo de la recursión mueve la
respuesta. Redondear solo los coeficientes a `float` explica poco de ella.
Es una propiedad del filtro del Proyecto 1, no de la teoría.

## H medida frente a la teórica

Con 5 s de ruido blanco a través del ecualizador real y el analizador en
modo H (vista lineal completa, 48 kHz), la medida coincide con la teórica
dentro de **0,19 dB y 0,98°** desde 100 Hz. Por debajo de 100 Hz la banda
de 31,5 Hz resuena unos 45 ms (constante de tiempo Q/(πf_b)), más que los
10 ms que supone NFR-14, y la ventana de H ya no la abarca con holgura.

## Preguntas para la defensa

- **¿Por qué con 0 dB la respuesta es exactamente plana?** Porque cada rama
  pesa A − 1 = 0 y solo queda la señal original.
- **¿Por qué una banda en +20 dB da exactamente 20 dB en su centro?** El
  extractor tiene ganancia 1 y fase 0 en su centro, y su rama pesa 9: 1 + 9
  = 10, que son 20 dB.
- **¿Cómo se calcula "a partir de sus coeficientes" si no se pueden leer?**
  Los coeficientes salen de `band_sos()`, la misma función que usa el
  ecualizador para cargarlos, así que son los mismos bit a bit.
- **¿Por qué el filtro real se aparta en graves?** Por la aritmética en
  `float` de biquads con polos muy cerca del círculo unitario.
- **¿Por qué la comparación de la gráfica 3 empieza en 100 Hz?** La banda de
  31,5 Hz resuena unos 45 ms, más de lo que supone NFR-14.
