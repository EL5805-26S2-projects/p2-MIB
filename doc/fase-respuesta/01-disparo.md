# Disparo del analizador

[← Índice](README.md)

**Requisitos:** FR-15. **Clases:** `instruments::spectrum_frame_gate`
([`include/instruments/spectrum_frame_gate.h`](../../include/instruments/spectrum_frame_gate.h)),
`instruments::scope_trigger` (M1), `dsp::refine_crossing` (M1).
**Issues:** #31 y la corrección de #89.

## Qué pide FR-15

El analizador ofrece un disparador con canal fuente, nivel, pendiente y modo
(inactivo, normal o único). Con el disparador activo, **cada cuadro se
calcula solo con muestras posteriores a un evento de disparo**; en modo
único se conserva el primer cuadro disparado hasta que el usuario lo rearma.

El disparo sirve para dos cosas: que la fase de X y Y tenga una referencia
fija (la fase de una senoidal solo tiene sentido respecto de un instante,
ver [la página siguiente](02-fase-referida-al-disparo.md)), y que el
espectro se calcule sobre el mismo tramo de una señal periódica en cada
cuadro.

## El mismo disparo que el osciloscopio

El cruce se detecta con `instruments::scope_trigger`, el disparo del
osciloscopio (M1):

- **Histéresis adaptativa:** después de un cruce, la señal tiene que volver
  a pasar el nivel menos una histéresis h antes de que cuente el siguiente.
  h es la mitad de la distancia entre el nivel y el extremo reciente de la
  señal, así que siempre queda dentro de la excursión. Sin histéresis, el
  ruido alrededor del nivel produce cruces falsos, **también en la
  pendiente contraria**.
- **Suavizado proporcional al período** para señales lentas y ruidosas, con
  su retardo compensado.
- **Posición sub-muestra** del cruce por interpolación lineal entre las dos
  muestras que lo rodean, refinada después con `dsp::refine_crossing()`
  sobre la señal de banda limitada (reconstrucción sinc enventanada). La
  interpolación lineal toma la cuerda entre dos muestras como si fuera la
  señal; a 10 kHz con Fs = 44,1 kHz (4,4 muestras por período) se equivoca
  en cerca de 1 µs, que son 5° de fase.

La primera versión (#31, PR #88) usaba el detector sin histéresis. Con ruido
disparaba en la pendiente contraria, medio período fuera de lugar:

| SNR | Señal | Primera versión: peor error y cuadros con más de 5° | Con `scope_trigger`: peor error |
|---|---|---|---|
| 40 dB | 100 Hz | 180°; 12 de 318 | 0,7° |
| 20 dB | 100 Hz | 180°; 939 de 1827 | 7,6° |
| 20 dB | 1 kHz | 180°; 464 de 3147 | 10,0° |

(Error medido como la fase de la senoidal limpia en el instante de
disparo, con disparo de subida en el nivel 0.)

NFR-7 (robustez del disparo del osciloscopio) pide menos del 10 % del
período, es decir 36°.

## La compuerta de cuadros

`spectrum_frame_gate` decide qué ventana puede calcular el analizador. Un
cruce en la posición p (índice de muestra más fracción) deja como primera
muestra válida floor(p) + 1, así que la ventana es [floor(p) + 1,
floor(p) + 1 + N). Solo se entrega cuando el historial ya tiene todas sus
muestras, de modo que un cuadro nunca mezcla muestras a través de un hueco
(NFR-2).

| Modo | Qué ventana entrega |
|---|---|
| Inactivo | Ninguna: el analizador usa la ruta sin disparo, un cuadro por avance |
| Normal | La del cruce **más reciente** cuya ventana ya está completa, cada cruce una sola vez |
| Único | La del primer cruce después del armado; luego nada hasta `rearm()` |

La primera versión atendía los cruces en orden (FIFO), uno por `render()`.
Con una senoidal de 1 kHz hay mil cruces por segundo, la cola se llenaba y
el analizador mostraba siempre el cruce más viejo que seguía en el
historial: **2,73 s de retraso**. Tomando el más reciente, el retraso es de
0,066 s (la ventana más un bloque), como en el osciloscopio
(`scope_trigger::latest_until()`).

El detector procesa la señal en todos los modos, también en inactivo. Así,
cuando el usuario cambia a normal, el disparo adaptativo ya pasó su
calentamiento (una ventana de 0,1 s en la que no informa cruces porque
todavía no conoce la excursión de la señal).

## Cambios de ajustes

- **Mismo modo y misma condición** (por ejemplo, el usuario cambió la
  vista): se conservan los cruces pendientes.
- **Otro nivel o pendiente:** los cruces viejos eran de otra condición y se
  descartan; el detector conserva lo que aprendió de la señal.
- **Otra fuente:** es otra señal, así que se olvida todo y el detector
  vuelve a calentarse.

## Preguntas para la defensa

- **¿Por qué hace falta histéresis?** Porque el ruido cerca del nivel cruza
  muchas veces en un mismo flanco, y sin histéresis también produce cruces
  "de subida" en el flanco de bajada. Con histéresis, después de un cruce
  la señal tiene que alejarse del nivel antes de que cuente otro.
- **¿Por qué la ventana empieza en floor(p) + 1?** Es la primera muestra
  posterior al cruce: así el cuadro usa solo muestras posteriores al
  disparo, como pide FR-15.
- **¿Por qué en modo normal se toma el cruce más reciente y no el más
  viejo?** Porque con señales rápidas los cruces llegan mucho más seguido
  de lo que se calculan cuadros; atenderlos en orden atrasaba la pantalla
  hasta la longitud del historial.
- **¿Para qué se refina el cruce?** La interpolación lineal toma la cuerda
  entre dos muestras; con pocas muestras por período eso desplaza el
  instante cerca de 1 µs, que a 10 kHz son 5° de fase.
- **¿Qué pasa si el usuario cambia la fuente del disparo?** El detector se
  reinicia, olvida los cruces y pasa otra vez por su calentamiento de
  0,1 s.
