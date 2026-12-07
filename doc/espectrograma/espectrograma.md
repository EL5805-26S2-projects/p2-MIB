# Diseño del espectrograma

**Requisitos:** FR-16 a FR-20, NFR-17 a NFR-21 y NFR-22.
**Interfaz:** [`instruments::spectrogram`](../../include/instruments/spectrogram.h)
**Implementación:** [`mib_spectrogram`](../../src/instruments/mib_spectrogram.cpp)
**GUI:** [`spectrogram_panel`](../../src/ui/spectrogram_panel.cpp)

## Representación y flujo

El espectrograma procesa A y B como dos señales sincronizadas. La GUI muestra
A arriba y B abajo, con el mismo eje horizontal de tiempo. Cada columna
corresponde a una ventana completa y lleva su instante en el centro de las
muestras analizadas. Sus valores son magnitudes lineales calibradas, una por
cada uno de los P puntos del eje de frecuencia.

El hilo de instrumentos llama a `push()`, segmenta las muestras y calcula las
columnas con la ventana de análisis, FFTW y la rejilla de frecuencia. La GUI no
calcula transformadas ni llama directamente al instrumento: recibe la imagen
reducida por el enlace existente. P corresponde al número de puntos de
frecuencia; la cantidad de píxeles horizontales y el tiempo visible son
parámetros de la presentación.

## Tw, resolución y avance

Para una frecuencia de muestreo Fs y una duración solicitada Tw, el número de
muestras de la ventana es

$$N = \max(3,\operatorname{round}(T_w F_s)).$$

Cada ventana usa Blackman. Al multiplicar la señal por una ventana, su
espectro se convoluciona con la transformada de Blackman: el lóbulo principal
determina cuánto deben separarse dos tonos y los lóbulos laterales cuánto se
derrama un tono hacia otras frecuencias. Blackman reduce ese derrame a cambio
de un lóbulo principal más ancho. La elección y sus medidas se explican en
[ventana y calibración del analizador](../analizador/02-ventana-y-calibracion.md).

La relación tiempo-frecuencia reutiliza el factor de la ventana de análisis
compartida con el analizador:

$$\Delta F_w = \frac{c}{T_w},\qquad T_w = \frac{c}{\Delta F_w},\qquad c=3{,}5.$$

El factor expresa el compromiso de la transformada de una señal enventanada:
una ventana más larga estrecha el lóbulo principal y ayuda a separar tonos,
pero hace que la imagen reaccione más tarde. Con c = 3,5, la resolución
mostrada cumple \(\Delta F_w \leq 4/T_w\), como pide NFR-18. La GUI permite
editar Tw entre 5 y 500 ms o editar su resolución equivalente; al cambiar uno,
actualiza el otro con la misma relación. El factor 3,5 mantiene la resolución
de dos tonos bajo el criterio de una caída de al menos 3 dB y deja margen
frente al límite de 4/Tw.

Si o es la fracción de traslape, el avance nominal entre ventanas es

$$H = (1-o)T_w,\qquad H_s=(1-o)N,$$

donde H está en segundos y Hs en muestras. La GUI permite o entre 0 y 0,9 y
muestra H. El instrumento conserva el avance fraccionario en muestras, en vez
de redondearlo en cada columna. Al redondear el inicio de una ventana a una
muestra, el centro de las muestras usadas se desvía del centro ideal a lo sumo
media muestra; por eso el espaciamiento medido cumple la tolerancia de una
muestra de NFR-19.

## Reconfiguración sin saltos temporales

El segmentador conserva el centro programado y el centro de la última columna
emitida. Si cambia el avance, programa el siguiente centro a un H nuevo de
distancia del último. Si solo cambia la duración de ventana y el avance queda
igual, conserva el calendario. Después calcula el inicio desde el centro y la
nueva longitud, ajustándolo cuando una ventana más larga pudiera quedar antes
de la columna anterior. Así mantiene la secuencia temporal ordenada sin
repetir columnas ni saltar un avance al cambiar Tw o el traslape.

El historial de muestras pertenece al instrumento y se conserva durante
`configure()`. `prepare()` reserva capacidad para la ventana máxima de 500 ms;
una reconfiguración dentro del rango de FR-17 no requiere descartar las
muestras que ya llegaron. La segmentación y el cálculo se hacen fuera del hilo
de audio, en el hilo de instrumentos.

## Reducción temporal: máximo por píxel

El número de columnas producidas puede superar el ancho de la pantalla. La
reducción divide el tiempo visible en píxeles, asigna cada columna al píxel
que contiene el centro temporal de esa columna y conserva, para cada punto de
frecuencia, la magnitud máxima entre las columnas asignadas. El máximo se
calcula por canal y frecuencia; A y B no se mezclan.

Esta reducción conserva una señal breve: aunque la senoidal aparezca en una
sola ventana y haya otras columnas en el mismo píxel, su máximo sigue
representado. La imagen mantiene el orden de tiempo y se desplaza con la señal.
El usuario puede elegir un intervalo visible de 1 a 30 s.

## Escala de color

El estimador recupera la amplitud de una senoidal mediante la ganancia
coherente de la ventana, \(2/\sum_n w[n]\); así, un tono de amplitud A se
entrega como A en unidades de escala completa. La GUI convierte esa magnitud
lineal a \(20\log_{10}(A)\) dBFS. Una magnitud cero se trata como
\(-\infty\) dBFS y cae en el extremo inferior del mapa. El
mapa viridis usa nueve puntos de control interpolados, desde violeta oscuro
para los niveles bajos hasta amarillo para los altos. Sus cambios de tono y
luminosidad ordenan los niveles sin depender solo de cambios de brillo, lo que
facilita comparar zonas adyacentes de la imagen. La interfaz permite elegir
el nivel superior; el inferior es ese nivel menos el rango dinámico, ajustable
entre 20 y 120 dB. La barra lateral muestra ambos extremos y el rótulo dBFS.

## Resultados medidos

[`tests/test_spectrogram.cpp`](../../tests/test_spectrogram.cpp) crea el
instrumento con la factory y verifica su interfaz pública. En la ejecución
con ASan y UBSan se obtuvieron estos resultados:

| Requisito | Malla | Resultado |
|---|---|---:|
| NFR-17, calibración ±1 dB | 4 Fs (32, 44,1, 96 y 192 kHz), cuatro frecuencias entre 20 Hz y 0,45 Fs, dos ejes | 32/32 |
| NFR-18, dos máximos y valle ≥3 dB | 3 Fs, P = 128/256/512, Tw = 40/80 ms, dos ejes; se revisó cada columna | 972/972 columnas |
| NFR-19, cadencia tras reconfigurar | 5 Fs, P = 128/512; cambios de Tw y traslape | 1198/1198 intervalos y 10/10 conteos estáticos |
| NFR-20, alineación del inicio | 4 Fs, Tw = 40/100 ms, traslape de 50/90 % | 16/16 |
| NFR-21, evento de una ventana | Fs = 48 kHz, 8 píxeles temporales y reducción de máximos | Pasó; el nivel quedó dentro de ±1 dB |

El benchmark [`BM_Spectrogram_Column`](../../benchmarks/bm_dsp.cpp) mide una
columna por iteración con dos canales, Fs = 48 kHz, Tw = 40 ms y traslape de
75 % (H = 10 ms). Medias de tres repeticiones:

| P | Tiempo por columna |
|---:|---:|
| 256 | 30,0 µs |
| 1000 | 32,8 µs |
| 2000 | 80,3 µs |

Se ejecutó con:

```sh
./builddir/bm_dsp --benchmark_filter=BM_Spectrogram_Column \
  --benchmark_min_time=0.1s --benchmark_repetitions=3
```

Google Benchmark advirtió que la biblioteca disponible está compilada como
DEBUG y que el escalado de frecuencia de CPU puede añadir variación. Por ello,
los tiempos sirven para comparar estos P bajo esa configuración; no se
presentan como tiempos de una compilación release.

## Preguntas para la defensa

- **¿Por qué una ventana más larga mejora la resolución?** La transformada de
  la ventana se estrecha en frecuencia al aumentar su duración, así los
  lóbulos de tonos cercanos se solapan menos.
- **¿Qué significa H y cómo evita el segmentador saltos?** H es el tiempo entre
  centros de ventanas. El calendario fraccionario se ancla a la última
  columna emitida y se reanuda con el nuevo avance al reconfigurar.
- **¿Por qué usar el máximo por píxel?** Una media podría atenuar un tono que
  aparece en una sola de varias columnas del píxel; el máximo conserva ese
  evento para mostrarlo.
- **¿Qué representa el color?** El nivel de magnitud en dBFS dentro del rango
  configurado; la barra identifica la correspondencia entre color y nivel.
