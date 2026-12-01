# Disparo

[← Índice](README.md)

**Requisitos:** FR-8, NFR-6 (≤ 1 µs), NFR-7 (robustez con 20 dB de ruido).
**Reutilizado por:** el analizador (M3-01 y M3-02).

Encontrar el instante en que la señal cruza un nivel `L` en la dirección
elegida, y ubicar ahí el tiempo 0 del cuadro para que la imagen quede quieta.

## Las piezas

```mermaid
flowchart LR
  x["x[n] canal fuente"] --> MA["moving_average<br/>(M muestras)"]
  MA --> y["y[n]"]
  y --> ET["excursion_tracker<br/>(mín y máx recientes)"]
  ET -->|h| TD["trigger_detector<br/>(histéresis + recta)"]
  y --> TD
  TD -->|cruce en y| D["− (M−1)/2"]
  D --> ST["scope_trigger<br/>(guarda eventos)"]
  ST -->|al dibujar| RC["refine_crossing<br/>(sinc)"]
  RC --> ref["instante de referencia"]
```

`adaptive_trigger` agrupa las cuatro primeras cajas; `scope_trigger` y el
refinamiento son del osciloscopio.

## 1. Detector con histéresis

Archivo: [`src/dsp/trigger_detector.cpp`](../../src/dsp/trigger_detector.cpp).

**Problema:** con ruido, la señal cruza el nivel varias veces en un mismo
flanco y cada cruce sería un disparo.

**Solución (Schmitt trigger):** una máquina de dos estados. Para la subida:

```mermaid
stateDiagram-v2
  Desarmado --> Armado: x < L − h
  Armado --> Desarmado: x ≥ L  →  ¡disparo!
```

Después de disparar, la señal tiene que bajar de `L − h` para volver a
armarse; el ruido más chico que `h` no puede hacerlo dentro del mismo
flanco. La bajada es el espejo (`L + h` y `x ≤ L`). Código en
[`process_sample()`, líneas 130–164](../../src/dsp/trigger_detector.cpp#L130-L164).

**Instante entre muestras (interpolación lineal).** El cruce ocurre entre la
muestra anterior `x₀` (antes del nivel) y la actual `x₁`. Si entre ellas la
señal fuera una recta `x₀ + (x₁ − x₀)·f` con `f` entre 0 y 1, igualando a
`L`:

  **f = (L − x₀) / (x₁ − x₀)**   →   cruce en la posición **n − 1 + f**

Ejemplo: `x₀ = 0,2`, `x₁ = 0,6`, `L = 0,5` → `f = 0,75`.

```cpp
const double fraction =
    (static_cast<double>(level_) - x0) / (static_cast<double>(x) - x0);
event.index = n - 1;
event.fraction = fraction;
```

El denominador nunca es 0: desde que se armó, todas las muestras quedaron
antes del nivel, así que `x₀ ≠ x₁`. Se calcula en `double` porque con índices
de millones un `float` perdería la parte fraccionaria.

## 2. Histéresis automática

Archivo: [`src/dsp/adaptive_trigger.cpp`](../../src/dsp/adaptive_trigger.cpp).

El usuario no elige `h`. Con `d` = distancia del nivel al extremo reciente de
la señal **del lado donde se rearma**:

  subida: **d = L − mínimo**   bajada: **d = máximo − L**   →   **h = 0,5 · d**

El umbral de rearme queda **a medio camino** entre el nivel y ese extremo:
la señal siempre lo alcanza, sea cual sea el nivel o la amplitud
([`update_hysteresis()`, líneas 237–247](../../src/dsp/adaptive_trigger.cpp#L237-L247)).

Con `L = 0` y una senoidal de amplitud `A` y 20 dB de ruido
(`σ = A/(10√2) ≈ 0,071A`), `h ≈ 0,5A`: unas 7σ, el ruido casi nunca llega.

El mínimo y el máximo los mide `excursion_tracker`
([`src/dsp/excursion_tracker.cpp`](../../src/dsp/excursion_tracker.cpp)) sobre
los últimos 0,1 s, dividido en 16 segmentos: guarda solo el mín y el máx de
cada segmento, así cuesta O(1) por muestra.

## 3. Suavizado según el periodo

Con el nivel en ±0,5A (permitido por NFR-7), el umbral queda a solo 0,25A
del nivel (unas 3,5σ). Una senoidal lenta muestreada rápido pasa miles de
muestras cerca del umbral y alguna muestra ruidosa termina disparando.

Por eso la detección usa la señal suavizada con un **promedio móvil** de `M`
muestras ([`src/dsp/moving_average.cpp`](../../src/dsp/moving_average.cpp)):

  **y[n] = (x[n] + … + x[n−M+1]) / M**, con la suma acumulada
  **S[n] = S[n−1] + x[n] − x[n−M]** (una suma y una resta por muestra)

- **Menos ruido:** promediar `M` muestras divide σ entre √M.
- **La senoidal casi no cambia** si `M` es chico respecto del periodo `T` (en
  muestras). Su ganancia es `G = sin(πM/T) / (M·sin(π/T))`; con **M = T/40**,
  `G = 0,999`.
- **Sin sesgo de tiempo:** el promedio es un filtro FIR simétrico (fase
  lineal) y retrasa todo exactamente **(M − 1)/2** muestras. Ese retraso se
  resta del cruce
  ([`process_sample()`, líneas 134–168](../../src/dsp/adaptive_trigger.cpp#L134-L168)).

`T` es la **mediana** de los últimos 5 intervalos entre cruces
([`note_crossing()`, líneas 185–216](../../src/dsp/adaptive_trigger.cpp#L185-L216)).
Las señales rápidas (`T < 60`, por ejemplo 1 kHz a 48 kHz) quedan con `M = 1`,
sin suavizar, así NFR-6 no se toca.

**Calentamiento:** durante la primera ventana (0,1 s) no se informan cruces,
porque todavía no se midió la excursión y `h` valdría 0.

## 4. Refinamiento con sinc

Archivo: [`src/dsp/crossing_refiner.cpp`](../../src/dsp/crossing_refiner.cpp).

La recta entre dos muestras no es la señal real: una senoidal es curva. Con
10 kHz a 44,1 kHz (4,4 muestras por periodo) y `L = 0,5A`, la recta se
equivoca **más de 1 µs** (NFR-6 pide ≤ 1 µs).

Se busca la raíz de la señal **reconstruida con sinc** (ver
[Traza](04-traza.md)):

  **g(t) = s · (x(t) − L)**, con `s = +1` (subida) o `−1` (bajada)

1. Se encierra la raíz entre dos posiciones enteras `a < b` con
   `g(a) < 0 ≤ g(b)`.
2. **Falsa posición:** la cuerda entre `(a, g(a))` y `(b, g(b))` corta el
   cero en **c = b − g(b)·(b − a)/(g(b) − g(a))**; `c` reemplaza al extremo
   con su mismo signo.
3. **Variante Illinois:** si un extremo se queda quieto dos pasos seguidos,
   su `g` se divide entre 2, lo que acelera la convergencia (6 a 10 pasos).

Código en
[`refine_crossing()`, líneas 54–112](../../src/dsp/crossing_refiner.cpp#L54-L112).
Resultado: de más de 1 µs a **menos de 10 ns**.

Se hace **al dibujar** el cuadro y no al detectar, porque necesita 16
muestras después del cruce.

## 5. Memoria de eventos

Archivo: [`src/instruments/scope_trigger.cpp`](../../src/instruments/scope_trigger.cpp).

Un cuadro disparado necesita las muestras hasta su borde derecho, que llegan
después. Así que los eventos se guardan en un anillo y se dibujan cuando ya
se pueden completar:

- `latest_until(límite)`: el evento más reciente que ya se puede completar
  (modos automático y normal).
- `first_between(desde, límite)`: el primero después de armar (modo único).

Se guarda un evento solo si está **al menos 5 ms después** del último
guardado ([`store()`, líneas 131–144](../../src/instruments/scope_trigger.cpp#L131-L144)).
Así 2 100 casillas cubren los 10,5 s del historial aunque la señal sea de
10 kHz. Cada evento guardado sigue siendo un cruce real.
