# Resolución, ventana y tiempo de reacción

[← Índice](README.md)

**Requisitos:** NFR-9, NFR-15, NFR-16. **Código:**
`instruments::spectrum_analyzer_policy::timing_for()`
([`include/instruments/spectrum_analyzer_policy.h`](../../include/instruments/spectrum_analyzer_policy.h)).
**Evidencia:** [`analizador-metodo.md`, secciones 1.2 y
1.4](../design/analizador-metodo.md#12-factor-c-y-duración-mínima).

## De la vista a la ventana

Para cada vista, `timing_for()` calcula todo a partir de una sola ventana,
así que ninguna cifra puede contradecir a otra:

$$
\Delta F_r = \max(4\,\delta_{\min},\ 2\ \text{Hz}), \qquad
T = \max\!\left(\frac{c}{\Delta F_r},\ 62{,}5\ \text{ms}\right), \qquad
N = \operatorname{round}(T\,F_s)
$$

con c = 3,5 y δ_min la menor separación local de la vista. Con eje
logarítmico δ es mínima en F1, así que la ventana resuelve más fino de lo
necesario en las frecuencias altas; NFR-9 se cumple igual y el máximo por
celda compensa el resto. El piso de 2 Hz da la ventana más larga posible:

$$
T_{\max} = \frac{3{,}5}{2\ \text{Hz}} = 1{,}75\ \text{s}
$$

Ejemplos: la vista lineal completa con P = 1000 da T = 62,5 ms; cualquier
vista donde 4δ < 2 Hz (lineal de 20 Hz, o logarítmica completa) da 1,75 s.

## Tiempo de reacción (NFR-15)

Con eje lineal, cuando aparece una senoidal, la magnitud en su frecuencia
debe quedar a ±1 dB de su valor final antes de 3/ΔFr + 0,1 s. Después de
aparecer, el tono ocupa una fracción q de la ventana; la amplitud medida
crece con esa fracción, ponderada por la ventana, y llega a −1 dB cuando el
tono cubre la mayor parte de ella. El primer cuadro que lo cumple puede
llegar hasta un avance después:

$$
t_{\text{reacción}} \approx q\,T + \text{avance} \le \frac{3}{\Delta F_r} + 0{,}1\ \text{s}
\quad\Rightarrow\quad
c = T\,\Delta F_r \lesssim \frac{3}{q}
$$

Por eso una ventana más larga mejora la resolución pero empeora la
reacción, y c tiene un máximo (4,27 para Blackman). Con c = 3,5 el peor
caso del estudio reacciona en 1278 ms contra un límite de 1600 ms en la
vista de 20 Hz.

En eje logarítmico NFR-15 no se exige. Ahí la ventana suele durar 1,75 s, y
eso es lo que se percibe como un espectro que "se actualiza lento": cada
cuadro mira los últimos 1,75 s de señal, aunque se dibujen 20 cuadros por
segundo.

## Avance entre cuadros (NFR-16)

NFR-16 pide un cuadro por cada 100 ms de señal o menos. El avance elegido
es

$$
\text{avance} = \min\!\left(50\ \text{ms},\ \frac{T}{4}\right)
$$

- 50 ms deja la mitad de margen en NFR-16 (y 20 cuadros por segundo).
- T/4 acorta el avance en las vistas anchas, donde la ventana es corta y
  NFR-15 es más exigente: con 96 kHz y P = 128 el límite de reacción es de
  102 ms, y el avance de 50 ms fijo dejaba solo 15 ms de margen, contra
  43 ms con T/4. En esas vistas cada cuadro cuesta muy poco.

La comparación de las cuatro reglas consideradas está en la [sección 1.4
del estudio](../design/analizador-metodo.md#14-avance-entre-cuadros).

## Historial

El analizador guarda, por canal, la ventana más larga más el avance más
largo: 1,75 s + 50 ms (`history_length()`). Así la ventana de cualquier
vista que termina en el último múltiplo del avance siempre está disponible.

## Preguntas para la defensa

- **¿Qué relación hay entre ΔFr, T y el tiempo de reacción?** T = c/ΔFr:
  más resolución exige más ventana, y el tono tarda una fracción de T en
  llenarla, así que la reacción crece con 1/ΔFr igual que el límite de
  NFR-15.
- **¿Por qué ΔFr = max(4δ, 2 Hz)?** Es la definición de NFR-9: no tiene
  sentido resolver más fino que unos pocos puntos de la vista, y 2 Hz acota
  la ventana a 1,75 s.
- **¿Por qué el espectro logarítmico reacciona lento?** Porque en esas
  vistas la resolución de 2 Hz exige 1,75 s de ventana; no es la tasa de
  refresco.
- **¿Por qué min(50 ms, T/4) y no un avance fijo?** Con ventanas cortas un
  avance fijo de 50 ms deja poco margen de reacción; T/4 lo mejora sin
  costo, porque esos cuadros son baratos.
