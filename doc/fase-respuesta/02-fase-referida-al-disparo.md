# Fase referida al disparo

[← Índice](README.md)

**Requisitos:** FR-14, NFR-13. **Funciones:** `dsp::trigger_phases()`,
`dsp::refined_frequency()`, `dsp::wrap_degrees()`
([`include/dsp/trigger_phase.h`](../../include/dsp/trigger_phase.h)), y
`dsp::cell_peaks()` con índices. **Issue:** #32.

## Qué pide NFR-13

Con el disparador activo, para una senoidal de 20 Hz a 10 kHz, la fase
mostrada en el máximo de su magnitud debe coincidir con la fase de la
senoidal **en el instante de disparo**, expresada como coseno, con ±5°.

"Expresada como coseno" fija la convención: para x(t) = A·cos(ω₀t + φ), la
fase en el instante p es ω₀p + φ. Con disparo de subida en el nivel L, el
coseno cruza L subiendo cuando su fase vale −arccos(L/A), así que esa es la
fase esperada en el instante de disparo (+arccos(L/A) en bajada).

## La fase que da el estimador

El estimador del analizador (M2) calcula, en cada punto fino de frecuencia
fᵢ, la DTFT calibrada de la ventana:

$$
X(f_i) = \frac{2}{\sum w}\sum_{n=0}^{N-1} w[n]\,x[n_0 + n]\,e^{-j\omega_i n},
\qquad \omega_i = 2\pi f_i / F_s
$$

con n₀ la primera muestra de la ventana. Su argumento es la fase **respecto
de la primera muestra**. Para una senoidal de frecuencia f₀ (la imagen en
−f₀ se desprecia):

$$
\arg X(f_i) = \theta_0 + \Delta\omega\,\frac{N-1}{2}, \qquad
\Delta\omega = \omega_0 - \omega_i
$$

donde θ₀ es la fase de la senoidal en n₀. El término Δω(N−1)/2 aparece
porque la Blackman es simétrica alrededor de su centro: su transformada es
real y positiva (en el lóbulo principal) **multiplicada por la fase lineal
de un retardo de (N−1)/2 muestras**.

## Por qué no basta corregir desde el inicio de la ventana

Lo inmediato es trasladar la fase del inicio al disparo con la frecuencia
del punto: φ(p) = arg X(fᵢ) − ωᵢ(n₀ − p). Pero fᵢ no es f₀: el punto fino
más cercano está a lo sumo a medio paso de la rejilla fina. El error queda

$$
\varepsilon = \Delta\omega\left(\frac{N-1}{2} + n_0 - p\right) \approx
\Delta\omega\,\frac{N}{2}
$$

Con el relleno de ceros ×4 del estimador, el paso fino es Fs/(4N), así que
|Δω| ≤ 2π/(8N) y el error llega a **π/8 = 22,5°**, cuatro veces la
tolerancia. Se midieron tres estrategias con un prototipo sobre el estimador
real (Fs de 44,1, 48 y 96 kHz, cuatro vistas, 60 senoidales por vista entre
20 Hz y 10 kHz con nivel y fase al azar):

| Estrategia | Peor error |
|---|---|
| Corregir desde el inicio de la ventana | 21–23° en todas las vistas |
| Referir a un disparo cercano al centro de la ventana | 2–9° |
| **Fase en el centro de la ventana + frecuencia refinada** (elegida) | 0,0–2,0° en casi todos los casos |

## La estrategia elegida

1. **Fase en el centro.** Si se refiere la ventana a su centro
   t_c = n₀ + (N−1)/2, su transformada es real y la fase lineal desaparece:

   $$
   \varphi_c = \arg X(f_i) + \omega_i\,\frac{N-1}{2} = \theta_0 + \omega_0\,\frac{N-1}{2}
   $$

   que es exactamente la fase de la senoidal en el centro de la ventana,
   **aunque fᵢ ≠ f₀**.

2. **Frecuencia refinada.** Para trasladar φ_c al disparo hace falta ω₀, no
   ωᵢ. Se estima con el vértice de la parábola que pasa por log|X| en tres
   puntos finos vecinos (interpolación espectral; en general con espaciado
   desigual, por eso se usa la forma de Newton). Para la Blackman con
   relleno ×4 el error de esa estimación es una fracción pequeña del paso
   fino. La parábola se toma **en el máximo local del lóbulo**
   (`local_peak()`), no en el punto i: en los flancos del lóbulo principal
   la parábola ya no encuentra el tono. Con una vista ancha el lóbulo de un
   tono ocupa varias celdas, y refinando en cada punto sus fases salían
   entre −135° y +170° para un tono de −90°; refinando en el máximo, todas
   dan −90° hasta −51 dB.

3. **Traslado al disparo:**

   $$
   \varphi(p) = \varphi_c - \hat\omega\,(t_c - p)
   $$

   envuelto a (−180°, 180°]. Como t_c − p es del orden de N/2, el error de
   ω̂ todavía se multiplica por media ventana, pero ahora es tan pequeño que
   el resultado queda dentro de 2°.

Cada punto de la vista toma el valor del punto fino de mayor magnitud de su
celda (`cell_peaks()`, como la magnitud en M2). La sobrecarga de
`cell_peaks()` con índices dice cuál fue, para conocer su frecuencia y sus
vecinos.

## El instante de disparo

El instante p que se usa es el del cruce refinado sobre la señal de banda
limitada (`refine_crossing()`, ver [Disparo](01-disparo.md)). Sin refinar,
a 10 kHz con Fs = 44,1 kHz la fase de un caso de prueba se desviaba 5,2°.
El instante refinado solo se usa si sigue antes de la primera muestra de la
ventana, para no romper FR-15.

Con ambos espectros, X y Y se refieren **al mismo instante de disparo**:
si B es A retrasada d muestras, la fase de Y en el pico es la de X menos
ω₀d.

## Limitación

El método supone que el pico de cada celda viene de una sola senoidal.
Cuando la ventana contiene menos de unos dos ciclos de f₀, la imagen en −f₀
se superpone al pico y sesga su fase y la frecuencia refinada. Es el caso de
20 Hz en una vista de 0 a Fs/2, donde la ventana dura 62,5 ms (1,3 ciclos):
el error llegó a 5–9°. No se corrige sin una ventana más larga, es decir,
una vista más fina; la magnitud tiene la misma limitación en esa vista (por
eso existe la ventana mínima de 62,5 ms de M2). Son los únicos casos que
fallan en las pruebas de aceptación, y el criterio automático acepta el
90 %.

## Preguntas para la defensa

- **¿Por qué la fase de X y Y necesita disparo?** Porque la fase de una
  senoidal depende del instante en que se mide; sin un instante fijo, cada
  cuadro tendría una fase distinta y no significaría nada.
- **¿Qué quiere decir "expresada como coseno"?** Que la fase es la de
  A·cos(ω₀t + φ): una senoidal que en el disparo está en su máximo tiene 0°,
  y en un cruce por cero de subida, −90°.
- **¿Por qué no basta con restar ωᵢ(n₀ − p)?** Porque fᵢ no es f₀, y el
  error en la fase lineal de la ventana es Δω·N/2: hasta 22,5° con el
  relleno ×4.
- **¿Por qué referir la fase al centro de la ventana?** Porque una ventana
  simétrica referida a su centro tiene transformada real: la fase en el
  centro es la de la senoidal sin importar el error de frecuencia.
- **¿Cómo se refina la frecuencia?** Con el vértice de la parábola por
  log|X| en tres puntos finos vecinos.
- **¿Por qué falla a 20 Hz en la vista completa?** La ventana tiene solo
  1,3 ciclos y la imagen en −20 Hz cae dentro del lóbulo principal.
