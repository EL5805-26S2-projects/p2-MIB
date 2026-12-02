# Cuadro y modos de disparo

[← Índice](README.md)

**Requisitos:** FR-6, FR-7, FR-8, NFR-16. **Clase:**
`instruments::mib_oscilloscope`
([`src/instruments/mib_oscilloscope.cpp`](../../src/instruments/mib_oscilloscope.cpp)).

`mib_oscilloscope` no calcula nada por sí mismo: **coordina** el historial,
el disparo, la traza y la autoescala, cada uno en su clase (una
responsabilidad por clase).

## Geometría de la pantalla

Cada cuadro tiene un **instante de referencia r** (tiempo 0 de la traza).
Con **S = 10 · s/div** segundos en pantalla, los bordes medidos desde `r`
son:

  **izquierda = posición_horizontal − posición_disparo · S**
  **derecha = izquierda + S**

Ejemplo: 1 ms/div, disparo al centro (0,5), sin desplazamiento → la pantalla
va de −5 ms a +5 ms. En muestras se multiplican por Fs
([`offsets()`, líneas 248–255](../../src/instruments/mib_oscilloscope.cpp#L248-L255)).

```
        izquierda                r (t = 0)                 derecha
 |---------|-------------------------▼---------------------------|
           |<-- posición_disparo·S -->|<-- (1 − posición)·S ---->|
```

## ¿Cuándo se puede dibujar un cuadro?

El cuadro de referencia `r` necesita las muestras hasta `r + derecha` y K = 16
más para la interpolación. Si la última muestra es `fin − 1`:

  **r ≤ fin − 1 − K − derecha**   (límite de completado)

([`completion_limit()`, líneas 270–274](../../src/instruments/mib_oscilloscope.cpp#L270-L274)).
Por eso un disparo de ahora se dibuja un poco después, cuando ya llegaron las
muestras de su lado derecho.

## Los modos

[`choose_reference()`, líneas 299–354](../../src/instruments/mib_oscilloscope.cpp#L299-L354):

```mermaid
flowchart TD
  M{Modo}
  M -->|Inactivo| I["referencia = límite de completado<br/>(la pantalla termina lo más tarde posible)<br/>un cuadro nuevo por cada push()"]
  M -->|Automático| A{"¿hay un evento completable<br/>no dibujado?"}
  A -->|sí| AT[cuadro disparado]
  A -->|no| A2{"¿pasaron 25 ms de señal<br/>sin cuadro?"}
  A2 -->|sí| AF[cuadro libre]
  A2 -->|no| AN[nada nuevo]
  M -->|Normal| N{"¿evento completable<br/>no dibujado?"}
  N -->|sí| NT[cuadro disparado]
  N -->|no| NN["nada: queda el último"]
  M -->|Único| U{"¿ya se dibujó?"}
  U -->|no| UT["primer evento después de armar"]
  U -->|sí| UN["nada hasta rearm()"]
```

**¿Por qué 25 ms en automático?** NFR-16 pide un cuadro cada 50 ms de señal o
menos, pero el osciloscopio solo puede revisarlo cuando lo llaman, después de
cada bloque. Con 25 ms de umbral, cualquier bloque menor a 25 ms deja los
cuadros a menos de 50 ms.

**"Cambió el cuadro".** `render()` devuelve `true` solo si hay una referencia
nueva o cambió la configuración. Si se cambió la escala en modo normal o
único y no hay disparo nuevo, se redibuja el último cuadro **alrededor del
mismo disparo**.

## Armar el cuadro

[`build_frame()`, líneas 380–406](../../src/instruments/mib_oscilloscope.cpp#L380-L406):

1. Si es un cuadro disparado, se **refina** la referencia con
   `refine_crossing()` sobre el canal fuente (ver [Disparo](03-disparo.md)).
2. Para cada canal visible, `scope_trace_builder` construye la traza de la
   ventana `[r + izquierda, r + derecha]` (ver [Traza](04-traza.md)). Un canal
   oculto entrega una traza vacía.

## Detenido y exploración

[`render()`, líneas 202–232](../../src/instruments/mib_oscilloscope.cpp#L202-L232):

- **Detenido** (FR-7): el historial está congelado. Solo se produce un cuadro
  cuando cambia la configuración, y se redibuja el último cuadro alrededor de
  su referencia con las escalas y desplazamientos nuevos.
- **Exploración** (FR-6): con `posición_horizontal` negativa la pantalla se
  mueve hacia el pasado, hasta 10 s, en marcha o detenido. Lo que cae fuera
  del historial queda sin traza.
- **Al reanudar** se vacían el historial y el disparo (ver
  [Historial](02-historial.md)).
