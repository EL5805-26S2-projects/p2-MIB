# Método del analizador de espectro

Cómo obtiene el analizador la magnitud en los P puntos de la vista, con qué
ventana, con qué duración y cada cuánto produce un cuadro, y por qué
(issue #22, M2-01).

Este documento es el registro del estudio y de las decisiones, con las
alternativas descartadas y las mediciones. La explicación del diseño final,
orientada a la defensa, está en [`doc/analizador/`](../analizador/README.md).

La evidencia está en `scripts/analizador/`. Todas las cifras de este
documento salen de `scripts/analizador/resultados/`, generados con
`correr_todo.sh` en la máquina descrita en `resultados/maquina.txt`
(Intel Core i7-1355U, 12 hilos, Linux; Python 3.14, numpy 2.3.5,
scipy 1.16.3, g++ 15.2, FFTW 3.3.10). Los nombres de los escenarios de las
tablas son los de `scripts/analizador/escenarios.py`.

## Decisiones

| # | Elemento | Valor |
|---|---|---|
| 1.1 | Ventana | Blackman |
| 1.2 | Resolución objetivo | ΔFr = max(4 δ_min, 2 Hz), con δ_min la menor separación entre puntos de la vista |
| 1.2 | Duración de la ventana | T = max(3,5 / ΔFr, 62,5 ms) |
| 1.3 | Rejilla fina | Bins de una FFT real con relleno de ceros a 4 veces N (Z = 4), y chirp-z solo en las celdas más angostas que un bin (híbrido) |
| 1.3 | Valor mostrado en cada punto | Máximo de la rejilla fina dentro de su celda |
| 1.3 | Calibración | Magnitud × 2 / Σw[n]: una senoidal de amplitud A se muestra como A |
| 1.4 | Avance entre cuadros | min(50 ms, T/4) |

La *celda* de un punto va desde el punto medio con su vecino izquierdo hasta
el punto medio con el derecho, medido en la escala del eje (aritmético en
lineal, geométrico en logarítmico). En los extremos se extiende media
separación hacia afuera y se recorta a [0, Fs/2].

Con eje logarítmico δ crece con la frecuencia, así que T se fija con el δ de
F1. La ventana resuelve entonces más fino de lo necesario en las frecuencias
altas, lo cual no afecta NFR-9, y el máximo por celda lo compensa. NFR-15
solo se exige con eje lineal.

La duración máxima es T = 3,5 / 2 Hz = 1,75 s.

## 1.1 Ventana

La resolución (NFR-9) exige una ventana larga, T ≥ c_mín / ΔFr. El tiempo de
reacción (NFR-15) exige una corta: el tono debe ocupar una fracción q de la
ventana para quedar a −1 dB de su valor final, y q·T más un avance debe
caber en 3/ΔFr + 0,1 s, lo que da T ≤ (3/q) / ΔFr. Ambas cotas dependen de
la ventana. c_mín se calcula exigiendo la caída de 3 dB entre dos tonos
iguales **para cualquier fase relativa**. NFR-12 necesita lóbulos por
debajo de unos −79 dB a 10 ΔFr: un tono 60 dB más débil se mide con ±1 dB
solo si la fuga del fuerte queda unos 19 dB por debajo de él.

`resultados/estudio_ventanas.txt`:

| Ventana | c mínimo (NFR-9) | c máximo (NFR-15) | Lóbulo a 10 ΔFr | Margen en NFR-12 |
|---|---|---|---|---|
| Hann | 2,45 | 4,09 | −93,3 dB | 14 dB |
| **Blackman** | **2,80** | **4,27** | **−104,6 dB** | **26 dB** |
| Kaiser β = 10 | 3,00 | 4,36 | −100,6 dB | 22 dB |
| Blackman-Harris | 3,25 | 4,45 | −120,4 dB | 41 dB |
| Hamming | 2,20 | 3,97 | −53,7 dB | no cumple |
| Flat-top | 5,20 | 5,02 | −98,9 dB | no cumple: c mín. > c máx. |

Se descartaron Hamming, que no cumple NFR-12, y flat-top, con la que
resolución y tiempo de reacción son incompatibles. Entre las que cumplen se
eligió **Blackman**: casi duplica el margen de Hann en el rango dinámico con
la misma sencillez de implementación (tres términos de coseno). Kaiser exige
implementar la función de Bessel I₀ sin ventaja sobre Blackman, y
Blackman-Harris deja el rango de c más estrecho. El costo de Blackman frente
a Hann es una ventana algo más larga y un rango de c más estrecho
(1,47 contra 1,64).

## 1.2 Factor c y duración mínima

### c = 3,5

`resultados/combinaciones_c_tmin.txt` (30 casos por escenario, método
híbrido):

| c | NFR-9 en el peor escenario | NFR-15, vista de 20 Hz (límite 1600 ms) | NFR-15, vista ancha a 16 kHz (límite 194 ms) |
|---|---|---|---|
| 3,0 | **93 %** (ancha, 16 kHz, P = 1000) | peor 1102 ms | peor 89 ms |
| **3,5** | **100 %** | **peor 1278 ms** | **peor 104 ms** |
| 4,0 | 100 % | peor 1453 ms | peor 119 ms |

El mínimo teórico de Blackman es 2,80, pero con c = 3,0 la caída de 3 dB
falla en el 7 % de los casos de una vista ancha: medida sobre puntos
discretos y con máximo por celda, la caída pierde parte de su margen.
c = 3,5 queda cerca del centro del rango válido (2,80–4,27), con 322 ms de
margen de reacción en la vista angosta. c = 4,0 deja ese margen en 147 ms.

### T mínima = 62,5 ms

Con la vista completa (P = 1000, 48 kHz), ΔFr ≈ 96 Hz y 3,5/ΔFr ≈ 36 ms. Un
tono de 20 Hz tiene su imagen en −20 Hz, demasiado cerca para esa ventana,
y su amplitud depende de la fase (`resultados/imagen_baja_frecuencia.txt`,
Blackman, peor de 16 fases):

| T | 20 Hz | 25 Hz | 30 Hz |
|---|---|---|---|
| 31,2 ms | 4,30 dB | 3,27 dB | 1,92 dB |
| 50,0 ms | 1,52 dB | 0,16 dB | 0,00 dB |
| 55,0 ms | 0,67 dB | 0,03 dB | 0,01 dB |
| **62,5 ms** | **0,16 dB** | 0,00 dB | 0,01 dB |
| 75,0 ms | 0,00 dB | 0,01 dB | 0,01 dB |

NFR-10 pide ±0,5 dB desde 20 Hz, y el error cruza ese valor cerca de 57 ms.
Con 62,5 ms queda en 0,16 dB. Con 75 ms bajaría a 0, pero el margen de
reacción en la vista más ajustada se reduciría de 43 a 31 ms (96 kHz,
P = 128, límite de 102 ms).

## 1.3 Método de evaluación y sobremuestreo

### Por qué el máximo por celda

Evaluar la DTFT solo en los P puntos pierde los tonos que caen entre dos
puntos. Con la T mínima la ventana puede resolver más fino que la separación
entre puntos y la pérdida puede ser total. En 150 casos aleatorios, ese
método cumple NFR-10 solo en el **78,7 %**, con errores de hasta
**43,4 dB** (`resultados/evaluar_nfr.txt`). Mostrar en cada punto el máximo
de una rejilla fina dentro de su celda resuelve el problema, y es la misma
idea del mínimo y el máximo por píxel del osciloscopio.

### Por qué el híbrido

La rejilla fina puede salir de dos fuentes:

- **Una FFT con relleno de ceros** da bins cada Fs/(Z·N) en toda la banda,
  con un costo independiente de la vista. Pero en vistas angostas las celdas
  son más angostas que un bin (en la vista de 20 Hz con P = 2000 a 48 kHz,
  unas 14 celdas por bin), la magnitud tiene que interpolarse y el máximo
  cae en el bin y no en la celda del tono.
- **Una chirp-z** (Bluestein) evalúa la DTFT en M puntos equiespaciados de
  cualquier tramo con FFT de tamaño ≥ N + M − 1. Es exacta en cualquier
  vista, pero en la parte alta de un eje logarítmico M llega a cientos de
  miles de puntos.

El híbrido usa los bins de la FFT donde cada celda contiene al menos uno, y
la chirp-z solo en las celdas más angostas que un bin.

Exactitud en los casos extremos (`resultados/casos_extremos.txt`, 40 casos
por requisito):

| Escenario | FFT sola, NFR-11 | Chirp-z sola | Híbrido |
|---|---|---|---|
| lin 990-1010 Hz, P = 2000, 48 kHz | **20,0 %** | 100 % | 100 % |
| lin 9990-10010 Hz, P = 640, 96 kHz | **65,0 %** | 100 % | 100 % |
| lin 275-325 Hz, P = 1000, 44,1 kHz | 92,5 % (NFR-12: 92,5 %) | 100 % | 100 % |
| log 10-100 Hz, P = 1000, 44,1 kHz | 97,5 % | 100 % | 100 % |
| Vistas anchas y log completo | 100 % | 100 % | 100 % |

La vista de 20 Hz es la que pide la gráfica 1 del informe.

Costo por cuadro y canal, Z = 4 (`resultados/costo_metodos.txt`, paso 6;
FFTW en precisión simple con las clases del programa, `dsp::real_fft` y
`dsp::chirp_z`, planes `FFTW_ESTIMATE`; tramos del híbrido agrupados por
duplicación, como en el resto del estudio):

| Escenario | N | FFT sola | Chirp-z sola | Híbrido |
|---|---|---|---|---|
| lin 0-Fs/2, P = 1000, 48 kHz | 3000 | 0,03 ms | 0,06 ms | 0,03 ms |
| lin 0-Fs/2, P = 2000, 96 kHz | 6000 | 0,06 ms | 0,12 ms | 0,06 ms |
| lin 1-3 kHz, P = 1000, 48 kHz | 20 979 | 0,20 ms | 0,14 ms | 0,20 ms |
| lin 900-1100 Hz, P = 1000, 48 kHz | 84 000 | 0,90 ms | 0,94 ms | 0,90 ms |
| lin 990-1010 Hz, P = 1000, 48 kHz | 84 000 | 0,91 ms | 0,89 ms | 0,89 ms |
| lin 9990-10010 Hz, P = 2000, 96 kHz | 168 000 | 1,90 ms | 1,29 ms | 1,33 ms |
| log 10 Hz-Fs/2, P = 1000, 48 kHz | 84 000 | 0,91 ms | 4,33 ms | 2,13 ms |
| log 10 Hz-Fs/2, P = 2000, 96 kHz | 168 000 | 1,92 ms | 12,99 ms | 6,39 ms |
| log 100 Hz-10 kHz, P = 1000, 48 kHz | 84 000 | 0,96 ms | 1,63 ms | 0,96 ms |

El estudio se midió primero con una FFT y una chirp-z propias del script y
planes `FFTW_MEASURE`. Después de #25 (decisión 7) se repitió con las clases
del programa; las cifras anteriores están en el historial de git de
`resultados/costo_metodos.txt` y llevan a las mismas conclusiones.

Los tiempos son aproximados. El i7-1355U combina núcleos de rendimiento y
de eficiencia, y las mediciones cortas varían según el núcleo en que se
ejecutan: en la vista lin 9990-10010 Hz el híbrido y la chirp-z sola hacen
exactamente el mismo trabajo y midieron 1,33 y 1,29 ms. Entre corridas la
variación es mayor: el paso 10 repite este mismo cálculo minutos después
(`resultados/costo_agrupacion.txt`, agrupación por duplicación) y sus
tiempos difieren de estos entre un 12 % menos y un 22 % más. Las
conclusiones se basan en proporciones entre métodos de 2 a 10 veces, que se
mantienen en ambas corridas.

La FFT sola queda descartada porque falla NFR-11 en las vistas angostas, y
la chirp-z sola porque cuesta hasta 13 ms por cuadro en eje logarítmico. Se
consideró también un híbrido que eligiera en cada vista el método más
barato. Entre los escenarios medidos solo mejora la vista lineal de 1 a
3 kHz, en 0,06 ms, y se descartó por la lógica adicional.

### Z = 4

| Z | Peor error de amplitud (NFR-10 permite 0,5 dB) | Híbrido, log 48 kHz | Híbrido, log 96 kHz |
|---|---|---|---|
| **4** | **0,07 dB** | **2,13 ms** | **6,39 ms** |
| 2 | 0,27 dB | 3,05 ms | 7,43 ms |

Con Z = 2 los bins son más gruesos y más celdas pasan a la chirp-z, que es la
parte cara: en eje logarítmico sale **más caro** que Z = 4 y además se pierde
margen de amplitud. En la mayoría de las vistas lineales sí es más barato
(por ejemplo, 0,11 contra 0,20 ms en la de 1 a 3 kHz), pero esas vistas cuestan
menos que el peor caso logarítmico, que es el que limita la carga.

## 1.4 Avance entre cuadros

NFR-16 pide un cuadro por cada 100 ms de señal o menos. NFR-15 es más
exigente en las vistas anchas con P pequeño: con 96 kHz y P = 128,
ΔFr ≈ 1500 Hz y el límite es de 102 ms.

`resultados/comparar_avance.txt` (30 casos por escenario):

| Regla | NFR-15, peor caso (96 kHz, P = 128, límite 102 ms) | Carga máx. (log, 96 kHz, P = 2000) | Margen en NFR-16 |
|---|---|---|---|
| (a) 50 ms fijo | 87 ms (margen 15 ms) | 26 % de un núcleo | 50 ms |
| **(b) min(50 ms, T/4)** | **59 ms (margen 43 ms)** | **26 %** | **50 ms** |
| (c) 25 ms fijo | 69 ms (margen 33 ms) | 51 % | 75 ms |
| (d) (b) en lineal, 100 ms en log | 59 ms (margen 43 ms) | 13 % | **0 ms** |

La carga se calcula con el costo por cuadro del híbrido medido en esta
máquina (paso 6, agrupación por duplicación) y dos canales. Con la
agrupación contigua que se eligió en #25 la carga baja; ver los riesgos.

Se eligió **(b)**: tiene el mejor margen en el caso más ajustado y cuesta lo
mismo que (a), porque el avance corto solo se activa en vistas anchas, donde
cada cuadro cuesta unos 0,05 ms. (c) duplica la carga sin mejorar el caso
crítico. (d) deja NFR-16 justo en el límite, y cualquier diferencia de
redondeo o de cómo se cuenten los 100 ms la haría fallar.

## Resultados del método elegido

`resultados/evaluar_nfr.txt` genera casos al azar como la evaluación
automática: Fs ∈ {16; 32; 44,1; 48; 96} kHz, P ∈ {128 … 2000}, vistas
lineales de 20 Hz a Fs/2 y logarítmicas desde 10 Hz, y tonos entre 20 Hz y
0,45 Fs con fase y amplitud aleatorias. Con 150 casos por requisito, el
híbrido cumple:

| Requisito | Eje lineal | Eje logarítmico |
|---|---|---|
| NFR-9 resolución | 100 % | 100 % |
| NFR-10 amplitud (peor error 0,07 dB) | 100 % | 100 % |
| NFR-11 frecuencia | 100 % | 100 % |
| NFR-12 rango dinámico | 100 % | 100 % |
| NFR-15 tiempo de reacción (menor margen 63 ms) | 100 % | no aplica |

En los casos extremos (`resultados/casos_extremos.txt`) también cumple el
100 % en todos los escenarios.

## Riesgos y pendientes

- **Carga de CPU.** En el peor caso (eje log, 96 kHz, P = 2000) un cuadro
  completo del analizador con ambos espectros cuesta 12,4 ms (mediana de
  `BM_SpectrumAnalyzer_Frame`, paso 11, en batería): alrededor de un 25 %
  de un núcleo con un cuadro cada 50 ms, sin contar el osciloscopio ni el
  espectrograma, que corren en el mismo hilo. Antes de #29 se estimaba un
  18 % a partir del paso 10, que mide solo las FFT y la chirp-z (4,58 ms
  por canal); el cuadro completo agrega unos 3 ms por aplicar la ventana,
  reordenar la rejilla fina (unos 900 000 puntos en esa vista) y tomar el
  máximo por celda. Si en M5 (#49) la tasa de refresco no se cumple, hay
  dos alternativas, **ninguna evaluada**: un avance de unos 90 ms solo con
  eje logarítmico, donde NFR-15 no aplica, que ahorraría casi la mitad de
  la carga y dejaría unos 10 ms de margen en NFR-16; o tomar el máximo por
  celda directamente sobre los valores sin reordenar, que toca la decisión
  3 de #25.
- **NFR-16 mientras se llena el historial.** Con eje log la ventana dura
  hasta 1,75 s. Resuelto en #26 (decisión 3): lo anterior a la primera
  muestra cuenta como cero y hay cuadros desde el primer avance.
- **Alcance de la evidencia.** Las señales son tonos puros sin ruido, y las
  definiciones de "entorno" y "máximo local" son las nuestras. La evaluación
  del profesor puede usar otras. Las pruebas de aceptación de #29, con el
  analizador en C++ y las mismas definiciones, cumplen en el 100 % de los
  casos (sección "Resultados de la aceptación (#29)").
- **Variación de las mediciones de tiempo** en procesadores con núcleos de
  rendimiento y de eficiencia; ver la sección 1.3.

## Qué implica para los siguientes issues

- **M2-02, eje (#23).** Además de los P puntos, con F1 y F2 exactos en los
  extremos, el eje tiene que dar los bordes de cada celda y la separación
  local δ de cada punto.
- **M2-03, ventana y calibración (#24).** Blackman, su ganancia coherente Σw
  y la constante c = 3,5. El espectrograma (#39) puede reutilizarlas: con
  `resolution_of(Tw) = 3,5/Tw` cumple el ΔFw ≤ 4/Tw de NFR-18 y queda por
  encima de los 2,80/Tw de la caída de 3 dB.
- **M2-04, estimador (#25).** La chirp-z se implementa sobre los envoltorios
  de FFTW del proyecto (CON-1). Los planes y los datos auxiliares de la
  chirp-z no pueden crearse en `render()`. El historial de cada canal debe
  guardar al menos 1,75 s más un avance. Las decisiones de implementación
  están en la sección siguiente.
- **M2-05, cuadros (#26).** Avance de min(50 ms, T/4), y qué hacer mientras
  se llena el historial. Las decisiones están en la sección "Decisiones de
  la producción de cuadros (#26)".

## Decisiones de implementación del estimador (#25)

| # | Decisión | Principio |
|---|---|---|
| 1 | Dos clases: `dsp::chirp_z` (Bluestein genérica) y `dsp::spectrum_estimator` (ventana, FFT con relleno, tramos de chirp-z y máximo por celda) | Una responsabilidad por clase |
| 2 | El estimador recibe N. La regla T = max(3,5/ΔFr, 62,5 ms), la T mínima y el avance viven en un encabezado de política del analizador | DRY: el espectrograma reutiliza el estimador con N = Tw·Fs. SSOT de la política |
| 3 | Dos etapas: valores complejos en la rejilla fina, con sus frecuencias, y después la reducción a magnitud máxima por celda | Abierto a extensión: M3 obtiene la fase y los espectros cruzados sin modificar el estimador |
| 4 | Un tramo de chirp-z por grupo contiguo de celdas más angostas que un bin, con la separación de la celda más angosta del grupo | Ver abajo |
| 5 | Tamaño de cada FFT: el menor par con factores 2, 3, 5 y 7 (real), o el menor con esos factores (chirp-z), calculado por una sola función | SSOT de la regla de tamaño |
| 6 | Planes con `FFTW_ESTIMATE` | Ver abajo |
| 7 | `scripts/analizador/costo_metodos.cpp` pasa a usar `dsp::chirp_z` y `dsp::real_fft` en lugar de su propia chirp-z | DRY: una sola implementación del algoritmo |

### 4. Agrupación de las celdas angostas

El estudio de M2-01 abría un tramo nuevo cada vez que el ancho deseado de la
rejilla se duplicaba. La alternativa es un solo tramo por grupo contiguo de
celdas angostas, con la separación de la más angosta. El costo de cada tramo
lo domina N (la FFT de Bluestein mide al menos N + M − 1), así que menos
tramos cuestan menos aunque cada uno tenga más puntos.

`resultados/agrupacion.txt` (paso 8, exactitud),
`resultados/planificacion.txt` (paso 9) y `resultados/costo_agrupacion.txt`
(paso 10, costo):

| | Duplicación | Contiguo |
|---|---|---|
| Casos aleatorios (150 por requisito) y casos extremos | 100 % en todo | 100 % en todo, cifras idénticas |
| Log 10 Hz-Fs/2, P = 2000, 96 kHz (2 tramos contra 1): solo las FFT del cuadro, `ESTIMATE` (paso 9) | 5,60 ms | **3,43 ms** |
| Ídem con `MEASURE` (paso 9) | 3,92 ms | **2,47 ms** |
| Ídem, cuadro completo con las clases del programa, `ESTIMATE` (paso 10) | 7,09 ms | **4,58 ms** |

Las demás vistas medidas generan los mismos tramos con ambas agrupaciones, y
en ellas los tiempos del paso 10 difieren hasta un 7 % entre las dos
agrupaciones con exactamente el mismo cálculo. En log 96 kHz la agrupación
contigua cuesta un 35 % menos, muy por encima de esa variación, y el paso 9
lo confirma con los dos modos de planificación. Se eligió la agrupación por grupos contiguos: la misma
exactitud, menor costo en el peor caso, menos código, y funciona aunque haya
más de un grupo de celdas angostas. El prototipo conserva `duplicacion` por
defecto para que los pasos 1 a 7 reproduzcan exactamente sus resultados;
`AGRUPACION=contiguo` reproduce esta decisión.

### 6. Planificación de FFTW

`resultados/planificacion.txt` (paso 9) mide, con los tamaños de la decisión
5, el tiempo de crear todos los planes de un cuadro, que es lo que costaría
`configure()`, y el de ejecutarlos una vez, que es lo que costaría
`render()`. Cada medición corre en un proceso nuevo para que FFTW no
reutilice lo que ya planificó.

| | `FFTW_ESTIMATE` | `FFTW_MEASURE` |
|---|---|---|
| Crear los planes | 2,2 a 10,2 ms | **0,7 a 18,1 s** |
| Cuadro, peor caso (log 10 Hz-Fs/2, P = 2000, 96 kHz, contiguo) | 3,43 ms | 2,47 ms |
| Cuadro, en general | — | entre un 15 % y un 42 % más rápido |

`configure()` corre cada vez que cambia la vista, en el mismo hilo que el
osciloscopio y el espectrograma, y la evaluación automática lo llama en cada
caso. Con `MEASURE` ese hilo quedaría hasta 18 s sin producir cuadros
(NFR-3, NFR-16) para ahorrar alrededor de 1 ms por cuadro. Guardar los planes
medidos en un archivo (*wisdom*) no resuelve el problema: los tamaños cambian
con cada vista. Se eligió `FFTW_ESTIMATE`, que además es el modo por defecto
de los envoltorios del proyecto. Con él, las FFT del peor cuadro tardan
3,4 ms por canal (paso 9), y las FFT y la chirp-z con las clases del
programa, 4,6 ms (paso 10). El cuadro completo del analizador, con la
ventana, el reordenamiento y el máximo por celda, se midió en #29: 12,4 ms
con ambos espectros, alrededor de un 25 % de un núcleo (ver los riesgos).

### 7. Costo con las clases del programa

`costo_metodos.cpp` ya no tiene su propia FFT ni su propia chirp-z: mide
`dsp::real_fft` y `dsp::chirp_z`, y el tamaño de la FFT con relleno lo da
`dsp::real_fft_size` a partir del Z·N que exporta `tamanos_escenarios.py`.
La regla de SciPy que usa el prototipo puede dar tamaños impares (84 375
para la vista lin 1-3 kHz), que `dsp::real_fft` no acepta, y en los demás
escenarios da tamaños que el programa no usa (337 500 en lugar de 336 000).
Los tramos de chirp-z los sigue decidiendo el prototipo, para poder comparar
Z y agrupaciones que el programa no usa; con su ancho de bin, un 0,4 % menor,
el límite entre celdas angostas y anchas puede moverse una celda, lo que no
cambia el costo de forma apreciable. Las cifras de costo de este documento
(secciones 1.3, 1.4, 4, 6 y los riesgos) son las de esta versión.

## Decisiones de la producción de cuadros (#26)

`instruments::mib_spectrum_analyzer` implementa `prepare()`, `configure()`,
`push()` y `render()` para X, Y y ambos. Isaac eligió cada decisión a partir
de alternativas presentadas:

| # | Decisión | Por qué |
|---|---|---|
| 1 | Un `dsp::sample_history` (de M1) por canal, de `history_length(Fs)` muestras: la ventana más larga (1,75 s) más el avance más largo | Reutiliza el historial del osciloscopio (DRY); el largo sale de las mismas reglas que la ventana y el avance (SSOT) |
| 2 | `push()` solo guarda. `render()` calcula como máximo un cuadro, que termina en el último múltiplo del avance contado con el índice absoluto del historial, y solo si se alcanzó un múltiplo nuevo | Los cuadros no dependen de cómo se troceen las muestras, y son los del estudio de NFR-15 y NFR-16 |
| 3 | Lo anterior a la primera muestra cuenta como cero: hay cuadros desde el primer avance | Así se midió NFR-15 en el estudio (la señal era cero antes del tono); un tono que aparece en t = 0 cumple el mismo límite |
| 4 | Si cambian la vista, P o el eje se reconstruye el estimador; si solo cambia la cantidad, no. En ambos casos el siguiente `render()` entrega de una vez un cuadro con los ajustes nuevos | La GUI responde sin esperar un avance; la reconstrucción ocurre en el hilo de instrumentos (NFR-1) |
| 5 | Solo se calculan los canales que pide la cantidad | Con X o Y sola el costo es la mitad |
| 6 | Hasta M3: H no da cuadros, los modos normal y único se comportan como inactivo, `rearm()` no hace nada y la fase es 0 con `phase_valid = false` | No se muestra nada que parezca H o una fase sin serlo |

Las pruebas están en `tests/test_spectrum_frames.cpp`: un cuadro por avance
con trozos de cualquier tamaño, cuadros idénticos con trozos distintos, X, Y
y ambos con canales distintos, cuadro inmediato al reconfigurar, sin cuadros
con H, y NFR-15 con el tono apareciendo al inicio y después, en una vista
ancha y en una angosta. Las pruebas de aceptación completas son de M2-08
(#29).

## Resultados de la aceptación (#29)

`tests/test_spectrum_analyzer.cpp` prueba el analizador por su interfaz,
como el arnés de evaluación, en una malla fija: Fs de 16; 44,1; 48 y 96 kHz,
y en cada una cinco vistas del estudio (lineal 0-Fs/2, 1-3 kHz y
990-1010 Hz; logarítmica 10 Hz-Fs/2 y 100 Hz-10 kHz), con frecuencias,
amplitudes y fases sorteadas con semilla fija. Las definiciones son las de
`evaluar_nfr.py`. Se exige el 100 % de los casos, aunque el enunciado acepta
el 90 %. Resultados (`resultados/aceptacion.txt`, paso 11, compilación
*release*):

| Requisito | Pide | Casos | Peor caso |
|---|---|---|---|
| NFR-9 | Dos tonos a ΔFr: caída ≥ 3 dB | 40 de 40 | 4,40 dB |
| NFR-10 | Amplitud ±0,5 dB, 20 Hz-0,45 Fs | 80 de 80 | 0,066 dB |
| NFR-11 | Máximo a ≤ 1 punto | 80 de 80 | 1 punto |
| NFR-12 | Tono 60 dB más débil, ±1 dB | 32 de 32 | 0,069 dB |
| NFR-15 | Reacción ≤ 3/ΔFr + 0,1 s (lineal) | 24 de 24 | margen de 66 ms |
| NFR-16 | Un cuadro cada ≤ 100 ms | 30 de 30 | 92,9 ms (bloques de 2048 a 44,1 kHz) |

En NFR-15 el tono aparece tanto al inicio, con el historial vacío, como
después de llenarlo. En NFR-16 la separación se mide desde el inicio de la
señal, con bloques de 64, 480 y 2048 muestras.

Costo por cuadro con ambos espectros (`BM_SpectrumAnalyzer_Frame`,
`resultados/costo_cuadro.txt`): empujar 50 ms de A y B y `render()`,
compilación *release*, 5 repeticiones. Se midió en batería, con la
preferencia de energía del procesador en `performance`
(`resultados/maquina.txt`), la condición normal de uso de la máquina:

| Vista | Mediana | Variación (cv) | Carga con un cuadro cada 50 ms |
|---|---|---|---|
| lin 0-Fs/2, P = 1000, 48 kHz | 0,084 ms | 12 % | 0,2 % |
| lin 990-1010 Hz, P = 1000, 48 kHz | 3,4 ms | 17 % | 7 % |
| log 10 Hz-Fs/2, P = 1000, 48 kHz | 8,1 ms | 16 % | 16 % |
| log 10 Hz-Fs/2, P = 2000, 96 kHz | 12,4 ms | 8 % | 25 % |

Los cuadros más caros son los de eje logarítmico, donde la ventana dura
1,75 s y el híbrido combina una FFT de 336 000 o 672 000 puntos con un tramo
de chirp-z.

## Interfaz gráfica (#27 y #28)

La pestaña "Analizador de espectro" sigue la estructura de la del
osciloscopio (M1): un panel (`gui::spectrum_panel`) que guarda los ajustes y
es el único punto de cambio, una pantalla (`gui::spectrum_view`) que dibuja
el cuadro más reciente con un temporizador de 30 Hz e informa su ancho en
píxeles como P, y dos grupos de controles: magnitud
(`gui::spectrum_magnitude_controls`, #27) y cantidad y vista
(`gui::spectrum_frequency_controls`, #28). Isaac eligió cada decisión a
partir de alternativas presentadas:

| # | Decisión | Por qué |
|---|---|---|
| 1 | El enlace con el hilo de los instrumentos es una plantilla genérica, `app::instrument_link<Ajustes, Cuadro>`, con búferes triples y una bandera atómica, sin mutex; `app::spectrum_link` es su versión para el analizador. `app::scope_link` (M1) queda como está; en el pulido de la entrega pasó a derivar de esta plantilla | El espectrograma puede reutilizarla (DRY) sin tocar M1 cerca de la entrega |
| 2 | La autoescala la calcula la GUI a partir del cuadro en pantalla (`app::autoscale()`): en dB, referencia en el múltiplo de 5 dB sobre el pico y dB/div 1-2-5 cuyas 10 divisiones llegan a la mediana del cuadro; en lineal, borde superior 1-2-5 sobre el pico | La interfaz del analizador no tiene autoescala y no puede ampliarse; la mediana estima el piso de ruido |
| 3 | Ampliar y reducir por 2 alrededor del centro y desplazar una división, en la escala del eje; F1 y F2 también se escriben. Todo pasa por `dsp::sanitize()`, la misma función del instrumento | La vista nunca sale de los límites de FR-12 y lo mostrado coincide con lo calculado (SSOT) |
| 4 | H aparece deshabilitada hasta M3 | El instrumento no da cuadros de H todavía |
| 5 | Pruebas sin Qt del enlace (también con el hilo real), de la escala de magnitud y de la navegación, y prueba manual en la aplicación | No hay infraestructura de pruebas de widgets en el proyecto |

Las funciones sin Qt (`app::magnitude_scale`, `app::frequency_navigation`)
contienen todo el cálculo de la pantalla y de los controles; los widgets
solo las llaman y dibujan.

Prueba en la aplicación (`--pipewire`, en la máquina del grupo; la
funcionalidad, con la compilación con ASan y UBSan):

- Con micrófono, X muestra la voz y los silbidos; con un archivo, X, Y y
  ambos se dibujan con los colores del osciloscopio. Con la ruta del canal B
  sin cambios Y coincide con X, y al mover el volumen Y sube o baja en dB
  mientras X queda igual.
- Ampliar, reducir, desplazar y escribir F1 y F2 funcionan en eje lineal y
  logarítmico sin salir de los límites; dB, lineal, referencia, dB/div y
  autoescala funcionan.
- Cuadros por segundo mostrados (NFR-3 pide al menos 10): con la
  compilación *release*, 20 en logarítmico 20 Hz-20 kHz, el máximo que
  permite su avance de 50 ms, y entre 30 y 32 en lineal, donde el límite es
  el temporizador de la pantalla (30 Hz); con ASan, que hace todo varias
  veces más lento, 15 y entre 16 y 17.
- En eje logarítmico de 20 Hz a 20 kHz el espectro tarda hasta unos 1,75 s
  en reflejar un cambio: es la ventana que exige la resolución de 2 Hz de
  NFR-9 en las celdas angostas (sección 1.2), no la tasa de refresco. En una
  vista lineal ancha la ventana dura 62,5 ms y la reacción es inmediata.
- Al cerrar, ASan reporta fugas solo en bibliotecas del sistema que Qt carga
  para el tema GTK (fontconfig, pango, gtk-3, glib), las mismas que aparecen
  aunque el programa salga sin abrir la ventana; ninguna pasa por el código
  del proyecto.

## Cómo reproducir

```bash
scripts/analizador/correr_todo.sh         # todos los pasos, unos 40 minutos
scripts/analizador/correr_todo.sh 6 7 10  # solo los pasos indicados
```

Los pasos 1 a 7 son el estudio de M2-01, los pasos 8 a 10 las mediciones
de #25, y el paso 11 la aceptación y el costo por cuadro del analizador en
C++ (#29), que compila el proyecto en *release* en `build-release`. Los pasos 6, 7 y 10 dependen de `costo_metodos.cpp`, que se compila
con las clases del programa: si estas cambian, basta con repetir esos tres. Cada corrida regenera las salidas de los pasos que ejecuta y
`resultados/maquina.txt`, que desde #29 anota también la alimentación y el
perfil de energía. Para medir tiempos conviene que la carga de la máquina
(`uptime`) esté por debajo de 1.

Requiere `numpy` y `scipy` (la chirp-z del prototipo es `scipy.signal.CZT`),
g++ y FFTW. El código de producción no usa numpy ni scipy.
