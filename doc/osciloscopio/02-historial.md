# Historial de muestras

[← Índice](README.md)

**Requisitos:** FR-6 (desplazarse por al menos 10 s), FR-7 (detener y
explorar). **Clase:** `dsp::sample_history`
([`include/dsp/sample_history.h`](../../include/dsp/sample_history.h),
[`src/dsp/sample_history.cpp`](../../src/dsp/sample_history.cpp)).
**Reutilizada por:** el analizador y el espectrograma.

## El problema

Las muestras llegan sin parar y el osciloscopio necesita las de los últimos
10 s: para armar cuadros alrededor del disparo (que necesitan señal de antes
y de después) y para explorar la señal con el osciloscopio detenido. Con un
arreglo normal, cada muestra nueva obligaría a correr todas las demás.

## Búfer circular

Un arreglo de tamaño fijo `C` que se recorre como un círculo: al llegar al
final se sigue escribiendo al inicio, encima de lo más viejo. Nada se mueve.

```mermaid
flowchart LR
  subgraph arreglo["arreglo de C casillas"]
    c0[0] --- c1[1] --- c2[...] --- cC[C-1]
  end
  cC -. "se vuelve al inicio" .-> c0
```

## Índice absoluto

Cada muestra recibe un número que nunca se repite: 0, 1, 2… Ese número es
también su tiempo: **`t = n / Fs`**. El disparo y la traza trabajan siempre
con índices absolutos.

- La muestra `n` está en la casilla **`n mod C`**.
- Si ya llegaron `E` muestras, las disponibles son las de
  **`[max(0, E − C), E)`**; las anteriores ya se sobrescribieron.

Ejemplo con `C = 16`: después de 40 muestras, están las 24 … 39, y la
muestra 26 está en la casilla 26 mod 16 = 10.

## Capacidad potencia de 2

Si `C = 2^k`, entonces `n mod C = n & (C − 1)`, una sola operación de bits.
Importa porque la interpolación lee unas 32 muestras por cada punto de la
pantalla
([`sample_history.h`, líneas 166–170](../../include/dsp/sample_history.h#L166-L170)):

```cpp
float at(index_type index) const noexcept {
  return buffer_[static_cast<std::size_t>(index) & mask_];  // mask_ = C - 1
}
```

Por eso `reserve()` redondea hacia arriba: si se piden 504 000 casillas, da
2^19 = 524 288. El historial queda un poco más largo, nunca más corto
([líneas 58–73](../../src/dsp/sample_history.cpp#L58-L73)).

## Escribir un bloque

[`push()`, líneas 106–132](../../src/dsp/sample_history.cpp#L106-L132):
el bloque se copia con a lo sumo **dos** `memcpy`: hasta el final del
arreglo (`head` muestras) y el resto desde el inicio.

```cpp
const std::size_t start = static_cast<std::size_t>(first) & mask_;
const std::size_t head = std::min(kept.size(), capacity - start);
std::memcpy(buffer_.data() + start, kept.data(), head * sizeof(float));
std::memcpy(buffer_.data(), kept.data() + head,
            (kept.size() - head) * sizeof(float));
```

Si un bloque trae más de `C` muestras, solo se guardan las últimas `C`, pero
el índice avanza por todas: así el índice sigue siendo el tiempo.

## Leer un tramo sin copiar

`view(first, count)`
([líneas 188–198](../../src/dsp/sample_history.cpp#L188-L198)) devuelve el
tramo como **dos pedazos** (`first` y `second`), porque puede cruzar el final
del arreglo. `contains(first, count)`
([líneas 162–169](../../src/dsp/sample_history.cpp#L162-L169)) dice si
todavía está disponible.

## En el osciloscopio

`mib_oscilloscope::prepare(fs)`
([`mib_oscilloscope.cpp`, líneas 81–99](../../src/instruments/mib_oscilloscope.cpp#L81-L99))
reserva un historial por canal para

  **N = ⌈(10 + 0,5) · Fs⌉** muestras

con la Fs real (nunca fija, CON-6). Los 0,5 s de margen dejan muestras para
la interpolación en el borde más viejo. A 48 kHz son 2^19 casillas: unos
10,9 s y 2 MiB por canal.

- **A y B alineados:** cada `push()` agrega la misma cantidad a los dos
  historiales, así que la muestra `n` de A y la `n` de B son del mismo
  instante (NFR-2).
- **Detenido:** `push()` no guarda nada; el historial queda congelado para
  explorarlo (FR-7).
- **Al reanudar:** los historiales se vacían. Si no, se pegaría la señal de
  antes y después de la pausa, y el disparo podría encontrar un cruce falso
  en la "costura".

## Tiempo real

Solo `reserve()` pide memoria, y se llama una vez en `prepare()`. `push()`,
`at()` y `view()` no reservan, no bloquean y no lanzan excepciones.
