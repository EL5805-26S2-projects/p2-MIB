# Método del analizador de espectro

Cómo obtiene el analizador la magnitud en los P puntos de la vista, con qué
ventana, con qué duración y cada cuánto produce un cuadro, y por qué
(issue #22, M2-01).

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

Costo por cuadro y canal, Z = 4 (`resultados/costo_metodos.txt`; FFTW en
precisión simple, planes `FFTW_MEASURE`):

| Escenario | N | FFT sola | Chirp-z sola | Híbrido |
|---|---|---|---|---|
| lin 0-Fs/2, P = 1000, 48 kHz | 3000 | 0,02 ms | 0,12 ms | 0,02 ms |
| lin 0-Fs/2, P = 2000, 96 kHz | 6000 | 0,04 ms | 0,24 ms | 0,04 ms |
| lin 1-3 kHz, P = 1000, 48 kHz | 20 979 | 0,41 ms | 0,17 ms | 0,41 ms |
| lin 900-1100 Hz, P = 1000, 48 kHz | 84 000 | 0,92 ms | 0,81 ms | 0,92 ms |
| lin 990-1010 Hz, P = 1000, 48 kHz | 84 000 | 0,92 ms | 0,82 ms | 0,83 ms |
| lin 9990-10010 Hz, P = 2000, 96 kHz | 168 000 | 1,71 ms | 1,20 ms | 1,24 ms |
| log 10 Hz-Fs/2, P = 1000, 48 kHz | 84 000 | 0,94 ms | 7,06 ms | 2,11 ms |
| log 10 Hz-Fs/2, P = 2000, 96 kHz | 168 000 | 1,76 ms | 17,16 ms | 4,83 ms |
| log 100 Hz-10 kHz, P = 1000, 48 kHz | 84 000 | 0,93 ms | 1,81 ms | 0,93 ms |

Los tiempos son aproximados. El i7-1355U combina núcleos de rendimiento y
de eficiencia, y las mediciones cortas varían según el núcleo en que se
ejecutan: en la vista lin 9990-10010 Hz el híbrido y la chirp-z sola hacen
exactamente el mismo trabajo y midieron 1,24 y 1,20 ms. Entre corridas la
variación es mayor: frente a una corrida anterior en la misma máquina, el
mismo día (en el historial de git de `resultados/costo_metodos.txt`), esta
fue entre un 21 % y un 57 % más rápida en todos los escenarios. Las conclusiones
se basan en proporciones entre métodos de 3 a 10 veces, que se mantienen en
ambas corridas.

La FFT sola queda descartada porque falla NFR-11 en las vistas angostas, y
la chirp-z sola porque cuesta hasta 17 ms por cuadro en eje logarítmico. Se
consideró también un híbrido que eligiera en cada vista el método más
barato. Solo mejora las vistas lineales de 200 Hz a 2 kHz, en menos de
0,5 ms, y se descartó por la lógica adicional.

### Z = 4

| Z | Peor error de amplitud (NFR-10 permite 0,5 dB) | Híbrido, log 48 kHz | Híbrido, log 96 kHz |
|---|---|---|---|
| **4** | **0,07 dB** | **2,11 ms** | **4,83 ms** |
| 2 | 0,27 dB | 3,00 ms | 5,71 ms |

Con Z = 2 los bins son más gruesos y más celdas pasan a la chirp-z, que es la
parte cara: en eje logarítmico sale **más caro** que Z = 4 y además se pierde
margen de amplitud. En la mayoría de las vistas lineales sí es más barato
(por ejemplo, 0,09 contra 0,41 ms en la de 1 a 3 kHz), pero esas vistas cuestan
menos que el peor caso logarítmico, que es el que limita la carga.

## 1.4 Avance entre cuadros

NFR-16 pide un cuadro por cada 100 ms de señal o menos. NFR-15 es más
exigente en las vistas anchas con P pequeño: con 96 kHz y P = 128,
ΔFr ≈ 1500 Hz y el límite es de 102 ms.

`resultados/comparar_avance.txt` (30 casos por escenario):

| Regla | NFR-15, peor caso (96 kHz, P = 128, límite 102 ms) | Carga máx. (log, 96 kHz, P = 2000) | Margen en NFR-16 |
|---|---|---|---|
| (a) 50 ms fijo | 87 ms (margen 15 ms) | 19 % de un núcleo | 50 ms |
| **(b) min(50 ms, T/4)** | **59 ms (margen 43 ms)** | **19 %** | **50 ms** |
| (c) 25 ms fijo | 69 ms (margen 33 ms) | 39 % | 75 ms |
| (d) (b) en lineal, 100 ms en log | 59 ms (margen 43 ms) | 10 % | **0 ms** |

La carga se calcula con el costo por cuadro del híbrido medido en esta
máquina y dos canales.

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

- **Carga de CPU.** En el peor caso medido (eje log, 96 kHz, P = 2000) el
  analizador ocupa un 19 % de un núcleo en esta corrida, y llegó a un 30 %
  en la corrida anterior (ver la sección 1.3), sin contar el osciloscopio ni
  el espectrograma, que corren en el mismo hilo. Esas cifras son del
  estudio de M2-01 (planes `MEASURE`, agrupación por duplicación); con las
  decisiones de #25 (agrupación contigua y `ESTIMATE`) el peor cuadro medido
  es de 3,4 ms, alrededor de un 14 %. Si en M5 (#49) la tasa de
  refresco no se cumple, hay una alternativa: un avance de unos 90 ms solo
  con eje logarítmico, donde NFR-15 no aplica. Ahorraría casi la mitad de
  esa carga y dejaría unos 10 ms de margen en NFR-16. **No está evaluada.**
- **NFR-16 mientras se llena el historial.** Con eje log la ventana dura
  hasta 1,75 s, así que el primer cuadro completo tarda eso en salir. No
  está claro si la evaluación cuenta los 100 ms desde el inicio de la señal.
  Hay que decidirlo en M2-05 (#26).
- **Alcance de la evidencia.** Las señales son tonos puros sin ruido, y las
  definiciones de "entorno" y "máximo local" son las nuestras. La evaluación
  del profesor puede usar otras. La verificación definitiva es M2-08 (#29),
  con el analizador en C++.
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
  se llena el historial (ver los riesgos).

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

`resultados/agrupacion.txt` (paso 8) y `resultados/planificacion.txt`
(paso 9):

| | Duplicación | Contiguo |
|---|---|---|
| Casos aleatorios (150 por requisito) y casos extremos | 100 % en todo | 100 % en todo, cifras idénticas |
| Cuadro en log 10 Hz-Fs/2, P = 2000, 96 kHz (2 tramos contra 1), `ESTIMATE` | 5,60 ms | **3,43 ms** |
| Ídem con `MEASURE` | 3,92 ms | **2,47 ms** |

Las demás vistas medidas generan los mismos tramos con ambas agrupaciones.
En ellas los tiempos del paso 8 llegan a diferir un 40 % entre las dos
corridas (por ejemplo, 0,41 y 0,57 ms en lin 1-3 kHz, con exactamente el
mismo cálculo), lo que confirma que la variación entre corridas es grande;
la diferencia en log 96 kHz la confirma el paso 9 con los dos modos de
planificación. Se eligió la agrupación por grupos contiguos: la misma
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
de los envoltorios del proyecto. Con él, el peor cuadro medido son unos
3,4 ms por canal: alrededor de un 14 % de un núcleo con dos canales y un
cuadro cada 50 ms.

## Cómo reproducir

```bash
scripts/analizador/correr_todo.sh         # todos los pasos, unos 40 minutos
scripts/analizador/correr_todo.sh 8 9     # solo los pasos indicados
```

Los pasos 1 a 7 son el estudio de M2-01 y los pasos 8 y 9, las mediciones de
#25. Cada corrida regenera las salidas de los pasos que ejecuta y
`resultados/maquina.txt`.

Requiere `numpy` y `scipy` (la chirp-z del prototipo es `scipy.signal.CZT`),
g++ y FFTW. El código de producción no usa numpy ni scipy.
