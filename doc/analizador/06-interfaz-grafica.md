# Interfaz gráfica

[← Índice](README.md)

**Requisitos:** FR-11, FR-12, FR-13, NFR-3. **Clases:**
`gui::spectrum_panel`, `gui::spectrum_view`,
`gui::spectrum_magnitude_controls`, `gui::spectrum_frequency_controls`
(`include/ui/`); `app::instrument_link`, `app::magnitude_scale`,
`app::frequency_navigation` (`include/app/`). **Decisiones:** [interfaz
gráfica en
`analizador-metodo.md`](../design/analizador-metodo.md#interfaz-gráfica-27-y-28).

## Estructura

Sigue la de la pestaña del osciloscopio (M1):

- `spectrum_panel` guarda la copia de la GUI de los ajustes y de la escala
  de magnitud, y es el **único punto de entrada** de un cambio de ajustes
  (`apply()`): valida la vista con `dsp::sanitize()`, la muestra en la
  pantalla y en los controles, y la envía al hilo de los instrumentos.
- `spectrum_view` dibuja el cuadro más reciente sobre 10 × 10 divisiones.
  Un temporizador de 30 Hz pide cuadros nuevos al enlace e informa los
  cuadros por segundo; el ancho de la pantalla en píxeles es P.
- `spectrum_magnitude_controls` (dB o lineal, referencia, dB/div,
  autoescala) y `spectrum_frequency_controls` (cantidad, F1, F2, eje,
  ampliar, reducir, desplazar) solo emiten cambios.

## Enlace con el hilo de los instrumentos

El analizador solo puede llamarse desde su hilo. La GUI deja los ajustes y
el pedido de rearmar en un `app::instrument_link<Ajustes, Cuadro>`
(`app::spectrum_link` para el analizador), y el hilo deja ahí los cuadros:
tres copias de cada valor (*triple buffer*) que se intercambian con un
índice atómico, y una bandera atómica para rearmar. Ningún lado espera al
otro y no hay mutex. Es una plantilla para que el espectrograma la
reutilice.

## Dibujo y escala de magnitud

Cada punto se dibuja en

$$
x = x_{\text{izq}} + \frac{s(f) - s(F_1)}{s(F_2) - s(F_1)}\,W, \qquad
y = y_{\text{inf}} - \text{fracción}(m)\,H
$$

con la misma coordenada s del [eje](01-eje-y-vista.md), y

$$
\text{fracción}(m) = \begin{cases}
\dfrac{20\log_{10} m - (\text{ref} - 10\cdot \text{dB/div})}{10\cdot \text{dB/div}} & \text{en dB} \\[2ex]
\dfrac{m}{\text{borde superior}} & \text{en lineal}
\end{cases}
$$

X se dibuja en el color del canal A y Y en el del canal B, los mismos del
osciloscopio (FR-11). La escala y la vista se aplican también a un cuadro
calculado antes de que cambiaran, hasta que llegue el siguiente.

## Autoescala

La interfaz del analizador no tiene autoescala, así que la GUI la calcula
con el cuadro en pantalla (`app::autoscale()`), contando los dos espectros
cuando se muestran ambos:

- **En dB:** la referencia es el múltiplo de 5 dB justo por encima del pico,
  y dB/div el menor de la secuencia 1-2-5 (1, 2, 5, 10, 20) cuyas 10
  divisiones llegan hasta la **mediana** del cuadro, una estimación del piso
  de ruido.
- **En lineal:** el borde superior es el menor valor 1-2-5 que no queda
  por debajo del pico.

## Navegación de la vista

Ampliar y reducir multiplican el ancho por 1/2 o por 2 alrededor del centro,
y las flechas desplazan una división (un décimo del ancho), siempre en la
escala del eje: en logarítmico se amplía por décadas, no por hertz. El
desplazamiento se detiene en el borde sin achicar la vista, y todo pasa por
`dsp::sanitize()`, así que la vista nunca sale de los límites. H se
habilitó en M3 (#34), junto con la gráfica de fase y los controles de
disparo.

## Preguntas para la defensa

- **¿Cómo llega un cambio de la GUI al instrumento sin mutex?** La GUI
  escribe en un búfer triple; el hilo de los instrumentos toma la copia más
  reciente con un intercambio atómico y llama `configure()`.
- **¿Por qué el ancho de la pantalla es P?** Para tener un punto por píxel:
  con el máximo por celda, ningún tono queda entre dos píxeles.
- **¿Cómo elige la autoescala los dB/div?** Para que las 10 divisiones
  cubran desde un poco sobre el pico hasta la mediana del espectro.
- **¿Cómo se garantiza que la vista no salga de los límites?** Ampliar,
  desplazar y escribir F1 y F2 terminan siempre en `dsp::sanitize()`, la
  misma función que usa el instrumento.
