# Autoescala

[← Índice](README.md)

**Requisitos:** FR-5 (escalas 1-2-5), FR-9, NFR-8. **Clases:**
`dsp::scale_sequence`
([`src/dsp/scale_sequence.cpp`](../../src/dsp/scale_sequence.cpp)),
`instruments::scope_autoscaler`
([`src/instruments/scope_autoscaler.cpp`](../../src/instruments/scope_autoscaler.cpp)),
rangos en [`include/instruments/scope_scales.h`](../../include/instruments/scope_scales.h).

## La secuencia 1-2-5

Las escalas son **m · 10ᵉ con m ∈ {1, 2, 5}**: 10, 20, 50 µs, 100, 200,
500 µs, 1 ms … 1 s. Los pasos son casi iguales en escala logarítmica (×2,
×2,5, ×2), así cada cambio agranda o achica la traza más o menos lo mismo.

**Exactitud.** 10⁻³ no existe exacto en binario. Los valores se calculan como
**m / 10^(−e)**, dividiendo entre una potencia de 10 exacta
([`decimal_value()`, líneas 45–51](../../src/dsp/scale_sequence.cpp#L45-L51)).
La división IEEE redondea bien, así que cada valor es igual (`==`) a su
literal: `0.005` en la secuencia es el mismo número que `0.005` escrito en el
código.

**"Más cercano" por cociente.** La distancia entre `x` y un valor `v` es
**|log(x/v)|**: 3 está más cerca de 2 (×1,5) que de 5 (×1,67)
([`nearest_index()`, líneas 115–127](../../src/dsp/scale_sequence.cpp#L115-L127)).

Los rangos de FR-5 (10 µs a 1 s por división y 1 mFS a 1 FS por división)
están una sola vez en `scope_scales.h`; la autoescala y los controles de la
GUI usan exactamente los mismos valores.

## Qué pide NFR-8

Para señales periódicas de 20 Hz a 10 kHz y 0,01 a 1 FS: pico a pico entre
el **30 % y el 80 %** de la altura, **2 a 6 periodos** en pantalla y el nivel
en el **50 % central** de la excursión. Todo se mide sobre los últimos
**0,25 s** (5 periodos de 20 Hz).

## Escala vertical

[`propose()`, líneas 137–179](../../src/instruments/scope_autoscaler.cpp#L137-L179).
Con pico a pico `V` y escala `d`, la ocupación es `V / (8d)` (8 divisiones).
Se elige **el menor valor 1-2-5 con d ≥ V/6**:

- Como `d ≥ V/6` → `V/(8d) ≤ 6/8 = 0,75`.
- El valor 1-2-5 anterior es menor que `V/6`, y dos valores seguidos se
  separan a lo sumo ×2,5, así que `d < 2,5·V/6` → `V/(8d) > 2,4/8 = 0,3`.

Siempre cae entre 30 % y 75 %, sin probar valores. Ejemplo: amplitud 1 FS
→ `V = 2`, `V/6 = 0,33` → `d = 0,5` → ocupación 50 %.

La traza se centra con **posición_vertical = −medio/d**: la GUI dibuja cada
valor `v` a `v/d + posición` divisiones del centro.

## Escala horizontal

**Periodo:** se cuentan los cruces de subida del **nivel medio** con un
`trigger_detector` de histéresis **0,4·V** (solo se rearma cerca del mínimo,
así una onda con ondulaciones cuenta un cruce por periodo). El periodo `T` es
la **mediana** de los intervalos
([`measure_period()`, líneas 86–114](../../src/instruments/scope_autoscaler.cpp#L86-L114)).

**Escala:** `10·(s/div)` segundos en pantalla; 2 a 6 periodos piden
`s/div ∈ [0,2T; 0,6T]`. Se elige **el menor valor 1-2-5 ≥ 0,24T**, que por el
mismo argumento del ×2,5 queda en `[0,24T; 0,6T)`: **2,4 a 6 periodos**.
Ejemplo: 10 kHz → `T = 100 µs` → `0,24T = 24 µs` → 50 µs/div → 5 periodos.

## Nivel de disparo

El **medio** de la excursión del canal fuente: el centro exacto del 50 %
central. La posición horizontal vuelve a 0.

## Qué no cambia

Canales ocultos o en silencio conservan su escala; sin periodo medible se
conserva s/div; modo, fuente y pendiente no cambian. `autoscale()` **solo
propone**: la GUI decide aplicarlo (ver [Flujo](01-flujo-gui-y-hilos.md)).
