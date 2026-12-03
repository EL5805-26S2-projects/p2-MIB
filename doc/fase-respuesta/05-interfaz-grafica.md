# Interfaz gráfica

[← Índice](README.md)

**Requisitos:** FR-13, FR-14, FR-15. **Clases:**
`gui::spectrum_phase_view`, `gui::spectrum_trigger_controls`,
`gui::trigger_condition_form` (`include/ui/`); `app::phase_display`
(`include/app/`). **Issue:** #34.

## Estructura

Sigue la de la pestaña del analizador (M2, ver
[su interfaz gráfica](../analizador/06-interfaz-grafica.md)):
`spectrum_panel` es el único punto de entrada de los ajustes, y los
controles solo emiten cambios. M3 agrega:

- **Gráfica de fase** (`spectrum_phase_view`), debajo de la de magnitud.
- **Controles de disparo** (`spectrum_trigger_controls`) junto a los de
  magnitud.
- **H habilitada** en el combo de cantidad.

```
 spectrum_view ──frame_changed──> spectrum_phase_view (se repinta)
 controles de disparo ──trigger_changed──> apply() ──> enlace
 "Rearmar" ──> enlace.request_rearm() ──> hilo de instrumentos ──> rearm()
```

La gráfica de fase dibuja **el mismo cuadro** que la de magnitud
(`spectrum_view::frame()`), en el mismo hilo de la GUI, con los mismos
márgenes laterales y la misma conversión de frecuencia a posición: una
frecuencia queda en la misma x en ambas gráficas.

## Gráfica de fase

- **Eje angular lineal** de −180° a 180°, con 8 divisiones de 45°
  (`app::phase_fraction()`).
- **Una curva por espectro**, con el color del canal (A amarillo, B azul),
  los mismos del osciloscopio (FR-11, FR-14).
- **Cuándo se muestra** (`app::phase_shown()`):
  - **H:** siempre, con o sin disparo.
  - **X y Y:** solo si el cuadro dice `phase_valid`, es decir, con disparo.
    Si no, la gráfica muestra el aviso **"La fase de X y Y requiere disparo
    (modo normal o único)"** (FR-14).
- **Tramos** (`app::phase_runs()`):
  - La curva se **corta donde la fase salta más de 180°** entre puntos
    vecinos: es el paso de −180° a 180°, no un cambio real, y sin el corte
    se dibujaría una raya vertical de lado a lado.
  - **Blanqueo:** no se dibuja la fase de los puntos cuya magnitud queda
    bajo el borde inferior de la gráfica de magnitud, ni de los que están
    más abajo del pico de su curva que el rango elegido en **"Fase
    visible"** (20, 40, 60 u 80 dB; 40 por defecto). Ahí la fase es la del
    ruido o del derrame, aleatoria de un cuadro a otro, y tapa la de las
    componentes que importan. El rango es relativo a cada curva: con un
    micrófono, el ruido queda unos 60 dB bajo un tono y por encima del
    borde de la escala, así que solo el rango lo blanquea; H con ruido
    blanco o con el ecualizador (±12 dB) se ve completa con 40 dB.

## H como ganancia

Con la cantidad H, la magnitud es una ganancia y no una amplitud en FS
(FR-13): las etiquetas y los controles usan **dB** y **×** en lugar de
**dBFS** y **FS** (`app::magnitude_unit()`). La escala, la autoescala y la
navegación son las mismas que para X y Y.

## Controles de disparo

Modo (inactivo, normal, único), fuente (A o B), pendiente, nivel en FS y
"Rearmar". "Rearmar" solo está activo en modo único, el único que afecta. El
título de la gráfica de magnitud dice "Disparado" o "Esperando disparo".

Las filas de **fuente, pendiente y nivel** son las mismas que las del
osciloscopio, porque ambos editan el mismo `instruments::trigger_condition`.
Para no duplicarlas se extrajeron a `trigger_condition_form`, que usan
`scope_controls` (M1) y los controles del analizador. En el osciloscopio no
cambiaron los widgets, los textos, los rangos ni las señales.

## Cómo se prueba

Lo que se puede probar sin Qt está en `app::phase_display` y tiene sus
pruebas (`tests/test_phase_display.cpp`). El dibujo se verificó con capturas
de la GUI renderizada sin pantalla (Qt *offscreen*) con cuadros del
analizador real. La prueba manual en la aplicación tiene su lista en el PR
#93 y sus resultados se registran en la [página de
resultados](06-pruebas-y-resultados.md).

## Preguntas para la defensa

- **¿Por qué la gráfica de fase usa el mismo cuadro que la de magnitud?**
  Para que ambas muestren siempre la misma medición; la de fase se repinta
  cuando la de magnitud recibe un cuadro nuevo.
- **¿Por qué se corta la curva en algunos puntos?** Porque la fase se
  envuelve en (−180°, 180°]: un salto de más de 180° entre vecinos es el
  paso de un extremo al otro, no un cambio real.
- **¿Qué es el blanqueo?** No dibujar la fase donde la magnitud está bajo
  el borde de su gráfica o más abajo del pico que el rango elegido, porque
  ahí la fase es la del ruido.
- **¿Por qué el rango es relativo al pico y no al borde de la escala?**
  Porque el ruido de un micrófono queda sobre el borde por defecto
  (−100 dBFS) y su fase aleatoria tapaba la del tono.
- **¿Por qué H se rotula en dB y no en dBFS?** Porque H es una ganancia, un
  cociente entre dos señales, no una amplitud referida a la escala
  completa.
- **¿Por qué se tocó el código del osciloscopio?** Para que las filas de
  fuente, pendiente y nivel no estuvieran duplicadas (la rúbrica penaliza la
  duplicación evidente); su comportamiento no cambió.
