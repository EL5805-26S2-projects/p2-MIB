# Respuesta en frecuencia H(ω)

[← Índice](README.md)

**Requisitos:** FR-11, FR-14, NFR-14. **Clases:**
`dsp::cross_spectrum_average`
([`include/dsp/cross_spectrum_average.h`](../../include/dsp/cross_spectrum_average.h)),
`instruments::response_estimator`
([`include/instruments/response_estimator.h`](../../include/instruments/response_estimator.h)),
`spectrum_analyzer_policy::response_timing_for()`. **Issues:** #33 y la
corrección de #36.

## Qué pide NFR-14

Si A es ruido blanco y B su salida a través de un sistema lineal e
invariante con respuesta impulsional de menos de 10 ms, después de 5 s de
señal la magnitud y la fase de H deben coincidir con las del sistema con
±0,5 dB y ±5°, en los puntos de la vista entre 50 Hz y 0,45 Fs donde la
ganancia supera −20 dB. CE-3 pide además que, con la misma señal en ambos
canales, |H| quede dentro de ±3 dB de 0 dB en toda la vista.

## Por qué Sxy/Sxx y no Y/X

Para un sistema LTI, Y(ω) = H(ω)·X(ω). Dividir los espectros de una sola
ventana, Y/X, falla donde X es pequeño: ahí cualquier ruido o derrame se
divide por casi cero. Se usa el estimador **H₁**, que divide promedios:

$$
\hat H(\omega) = \frac{\hat S_{xy}(\omega)}{\hat S_{xx}(\omega)}, \qquad
\hat S_{xy} = \langle X^*\,Y\rangle, \quad \hat S_{xx} = \langle |X|^2\rangle
$$

- El ruido en B que no está correlacionado con A se promedia hacia cero en
  Sxy, en lugar de sumarse a H.
- Una ventana en la que X es débil en cierta frecuencia **pesa poco** en
  el promedio, en vez de dominarlo.
- El factor de calibración y la ventana son comunes a X y Y y se cancelan
  en el cociente.
- La fase de H compara B con A, así que **no necesita disparo** (FR-14).

Donde Sxx queda más de 100 dB por debajo de su máximo, A no tiene energía en
esa frecuencia (por ejemplo, si la entrada es una senoidal) y H no está
definida: se entrega 0.

## La ventana de H: al menos 0,5 s

Si la ruta retrasa B un tiempo τ, la ventana de B ya no ve las mismas
muestras que la de A. En Sxy solo se correlaciona la parte común, y |H| sale
reducido por la autocorrelación normalizada de la ventana en el retardo
τ. Para un retardo puro de 10 ms (el peor caso de NFR-14) con Blackman:

| Duración de la ventana | Sesgo de \|H\| |
|---|---|
| 62,5 ms (la de una vista ancha de M2) | −2,00 dB |
| 125 ms | −0,50 dB |
| 250 ms | −0,12 dB |
| 500 ms | −0,03 dB |

La parte de B que no corresponde a la ventana de A también se promedia como
ruido y afecta la fase. En las pruebas de aceptación:

| Ventana mínima | Peor error de magnitud | Peor error de fase | Casos de fase dentro de ±5° |
|---|---|---|---|
| 0,25 s | 0,31 dB | 5,09° | 17 de 18 |
| **0,5 s** (elegida) | 0,17 dB | 3,08° | 18 de 18 |

Por eso H tiene su propia ventana, N_H = máx(N de la vista, 0,5 s·Fs), con
su propio estimador. No necesita la resolución de la vista (los sistemas de
NFR-14 tienen H suave), pero sí una ventana larga respecto del retardo. El
avance sigue la regla de M2: mín(50 ms, T/4), que con 0,5 s da 50 ms y un
cuadro nuevo cada 50 ms de señal (NFR-16).

## Cuántas ventanas se promedian

El promedio es exponencial con arranque rápido: la k-ésima ventana pesa

$$
\alpha_k = \max\!\left(\frac{1}{k},\ \frac{1}{M}\right), \qquad
S \leftarrow (1-\alpha_k)\,S + \alpha_k\,S_{\text{ventana}}
$$

- Las primeras M ventanas forman un **promedio simple** (no hay sesgo hacia
  cero al inicio).
- Después es un **promedio exponencial** con memoria de unas M ventanas,
  para que H siga un cambio de la ruta (el usuario mueve el ecualizador).
- M = 2 s / avance = **40 ventanas** de 0,5 s, que cubren 2,5 s de señal.
  Converge mucho antes de los 5 s de NFR-14.

Los 2 s son una **constante de tiempo**, no el tiempo de asentamiento.
Después de un cambio de la ruta de ganancia g₀ a g₁, lo que queda del valor
viejo decae como e^{−t/2 s}:

$$
|H|(t) \approx g_1 + (g_0 - g_1)\,e^{-t/2\,\text{s}}
$$

Un cambio pequeño se ve enseguida, pero uno grande tarda varias constantes
de tiempo en quedar dentro de 1 dB: unos 5 s para 6 dB y unos 10 s para
24 dB. En la prueba manual, al bajar el volumen a −24 dB, |H| quedó plana
en −24 dB en unos 10 s, como predice la fórmula.

Un promedio acumulado (que solo se reinicia al reconfigurar) sería un poco
más exacto con señales estacionarias, pero no reaccionaría a cambios de la
ruta, porque el analizador no se entera de ellos.

## Puesta al día en render()

`render()` promedia **todas** las ventanas de H pendientes que sigan en el
historial, terminando en múltiplos del avance, no solo la última. Así H no
depende de cada cuánto se llame a `render()` ni de cómo se trocee la señal:
si el arnés empuja 5 s de una vez y llama `render()` una sola vez, H igual
promedia todas las ventanas que caben en el historial.

## Un punto de la vista: el punto fino más cercano

En X y Y cada punto toma el máximo de su celda, para acotar el *scalloping*
(M2). En H eso no sirve: H es suave, no hay *scalloping* que acotar, y con
un retardo su fase gira muy rápido con la frecuencia (9,5 ms dan 205°
dentro de una celda de 24 Hz). Con el máximo de la celda, la fase caía en
cualquier punto de la celda y el error llegaba a 178°. Por eso H toma, en
cada punto, **el punto fino más cercano a su frecuencia**.

## H con disparo

FR-15 pide que con disparo cada cuadro use solo muestras posteriores a un
evento de disparo. Todas las ventanas que empiezan después del primer
disparo desde el armado lo cumplen. Por eso H con disparo espera ese primer
disparo y desde ahí promedia todas las ventanas siguientes:

- **Normal:** entrega un cuadro por avance, como sin disparo.
- **Único:** espera a que el promedio tenga su memoria completa (`settled()`),
  entrega ese cuadro y lo conserva hasta "Rearmar".

La primera versión agregaba una sola ventana por cuadro disparado, y el
modo único entregaba H de **una sola ventana**. Con ruido blanco a través
de un retardo de 9,5 ms:

| Fs | Modo | Primera versión | Ahora |
|---|---|---|---|
| 16 kHz | normal | 0,47 dB, 3,3° | 0,16 dB, 3,6° |
| 16 kHz | único | 19,2 dB, 133° | 0,16 dB, 3,9° |
| 48 kHz | único | 7,8 dB, 86° | 0,18 dB, 3,7° |

Un cambio de cantidad o de modo de disparo reinicia el promedio, y
"Rearmar" en modo único también.

## Preguntas para la defensa

- **¿Por qué Sxy/Sxx y no Y/X?** Porque Y/X de una ventana explota donde X
  es débil, y no promedia el ruido. H₁ divide promedios: el ruido no
  correlacionado se cancela en Sxy y las ventanas débiles pesan poco.
- **¿Por qué la fase de H no necesita disparo?** Porque compara B con A en
  la misma ventana: el instante de referencia se cancela en conj(X)·Y.
- **¿Por qué una ventana de 0,5 s si la vista pide menos?** Porque el
  retardo de la ruta desalinea las ventanas de A y B; con 62,5 ms un retardo
  de 10 ms baja |H| 2 dB.
- **¿Cuántas ventanas se promedian?** Unas 40 (2 s de memoria con un avance
  de 50 ms); las primeras forman un promedio simple y después es
  exponencial.
- **¿Por qué exponencial y no acumulado?** Para que H siga los cambios de la
  ruta; con una constante de tiempo de 2 s, un cambio de 24 dB se asienta
  en unos 10 s.
- **¿Por qué tarda 10 s en asentarse si la memoria es de 2 s?** Porque 2 s
  es la constante de tiempo: lo viejo se reduce a un 37 % cada 2 s, y para
  que un cambio de 24 dB quede dentro de 1 dB hacen falta casi 5 de ellas.
- **¿Por qué H no usa el máximo de la celda?** Porque H es suave y su fase
  cambia rápido con un retardo; se toma el punto fino más cercano a cada
  frecuencia.
- **¿Qué hace H en modo único?** Espera el primer disparo, promedia las
  ventanas siguientes hasta tener su memoria completa, entrega ese cuadro y
  lo conserva hasta el rearme.
