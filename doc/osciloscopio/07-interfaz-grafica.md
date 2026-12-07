# Interfaz gráfica

[← Índice](README.md)

**Requisitos:** FR-4 a FR-9, FR-10 (ancho P), NFR-3 (≥ 20 cuadros/s).
**Archivos:** `src/ui/scope_panel.cpp`, `scope_view.cpp`,
`scope_controls.cpp`, `scale_selector.cpp`, `graticule.cpp` y
`include/ui/unit_format.h`.

## Quién hace qué

```mermaid
flowchart TB
  MW[MainWindow<br/>pestaña Osciloscopio] --> P[scope_panel<br/>dueño de la configuración]
  P --> V[scope_view<br/>dibuja]
  P --> C[scope_controls<br/>edita]
  C --> S[scale_selector<br/>escalas 1-2-5]
  V --> G[graticule<br/>retícula y leyenda]
  P <-->|scope_link| W[hilo de instrumentos]
```

- **`scope_panel`** guarda la configuración que eligió el usuario. Su método
  `apply(s)` es la **única puerta** para cambiarla: la guarda, se la da a la
  pantalla y la manda al osciloscopio
  ([`scope_panel.cpp`, líneas 122–128](../../src/ui/scope_panel.cpp#L122-L128)).
  Así la pantalla y el instrumento nunca quedan en desacuerdo por más de un
  cuadro.
- **`scope_view`** dibuja. No guarda señal: lee el cuadro del enlace.
- **`scope_controls`** edita la configuración y avisa cada cambio.

## Cómo se refresca la pantalla

Un `QTimer` cada **33 ms** (unos 30 por segundo, sobre los 20 de NFR-3) llama
a `poll_frame()`
([`scope_view.cpp`, líneas 87–99](../../src/ui/scope_view.cpp#L87-L99)). Si
`link->update_frame()` trae un cuadro nuevo, llama a `update()`, que **encola**
un repintado (Qt junta varios en uno). `paintEvent()` lee el cuadro en su
lugar, sin copiarlo. Arriba a la derecha se muestran los **cuadros/s**
medidos.

## De (tiempo, valor) a pixeles

Con un área de `W × H` pixeles, `S = 10·s/div` y
`t_izq = posición_horizontal − posición_disparo·S`
([`x_of()`, líneas 131–137](../../src/ui/scope_view.cpp#L131-L137);
[`y_of()`, líneas 152–160](../../src/ui/scope_view.cpp#L152-L160)):

  **x = izquierda + (t − t_izq) / S · W**
  **y = centro − (v / (FS/div) + posición_vertical) · H / 8**

- `v / (FS/div)` es el valor en divisiones; sumar la posición sube la traza.
- Una división son `H/8` pixeles; el signo menos es porque en pantalla la
  `y` crece hacia abajo.

Ejemplo: con 0,1 FS/div, `v = 0,25` queda 2,5 divisiones sobre el centro.

Se usan las escalas **actuales** de la GUI, así un cambio se ve de inmediato
aunque el cuadro se haya calculado antes.

## Qué se dibuja

- La retícula de 10 × 8 (`draw_graticule`, compartida con los otros
  instrumentos).
- Las trazas A (ámbar) y B (cian), recortadas al área de la pantalla
  ([`draw_trace()`, líneas 203–218](../../src/ui/scope_view.cpp#L203-L218)).
- Un triángulo arriba en `t = 0`, lleno si el cuadro está disparado.
- Un triángulo a la izquierda en el nivel de disparo, del color del canal
  fuente.
- Estado ("Disparado", "Sin disparo", "Detenido"), escalas y leyenda.

## El ancho P

El instrumento no conoce los pixeles. Al cambiar de tamaño, `scope_view`
emite `width_changed(W)`
([`resizeEvent()`, líneas 105–108](../../src/ui/scope_view.cpp#L105-L108)) y el
panel manda `settings.width = W`: un punto por pixel (FR-10).

## Los controles

- **Canal A / B:** visible, escala (1 mFS a 1 FS/div), posición en divisiones.
- **Horizontal:** escala (10 µs a 1 s/div), posición en segundos (±10 s),
  Detener/Continuar.
- **Disparo:** modo, fuente, pendiente, nivel (FS), posición (% del ancho),
  Rearmar (solo en modo Único).
- **Autoescala.**

**Escalas exactas.** `scale_selector` es una lista cuyos elementos son
exactamente los valores de `scale_sequence`, con el número guardado como dato
del elemento. No se puede elegir una escala que no sea 1-2-5.

**Sin eco.** Cuando llega la autoescala, `set_settings()`
([`scope_controls.cpp`, líneas 235–268](../../src/ui/scope_controls.cpp#L235-L268))
actualiza los widgets con `QSignalBlocker`, que silencia sus señales mientras
cambian; si no, cada widget avisaría un "cambio" de vuelta.
