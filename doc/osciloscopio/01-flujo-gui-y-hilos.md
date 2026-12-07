# Flujo entre la GUI y los hilos

[← Índice](README.md)

## Tres hilos

| Hilo | Qué hace | Reglas |
|---|---|---|
| Audio (servidor de audio) | Corre la ruta del P1 y copia A y B a la cola | Sin reservar memoria, sin bloqueos, sin E/S (NFR-1) |
| Instrumentos (`app::instrument_worker`) | Alimenta a los instrumentos y les pide cuadros | Único hilo que llama al osciloscopio |
| GUI (Qt) | Dibuja y atiende los controles | Nunca llama al osciloscopio |

El osciloscopio tiene una interfaz **síncrona y no segura entre hilos**: solo
un hilo puede usarlo. Ese hilo es el de instrumentos. La GUI se comunica con
él a través de un **enlace**, `app::scope_link`, sin mutex.

## El recorrido completo

```mermaid
sequenceDiagram
  participant Au as Hilo de audio
  participant Q as frame_queue
  participant W as instrument_worker
  participant O as mib_oscilloscope
  participant L as scope_link
  participant G as GUI (scope_panel / scope_view)

  Au->>Q: push(A, B) (sin bloqueo, M0)
  G->>L: request_settings(s)
  loop cada paso del hilo de instrumentos
    W->>L: take_settings() / take_rearm() / take_autoscale_request()
    W->>O: configure() / rearm() / autoscale()
    W->>Q: pop(A, B)
    W->>O: push(A, B)
    W->>O: render(link.frame_slot())
    W->>L: publish_frame()
  end
  loop cada 33 ms (QTimer)
    G->>L: update_frame()
    G->>G: paintEvent(): dibuja link.frame()
  end
```

El ciclo del hilo de instrumentos está en
[`src/app/instrument_worker.cpp`, líneas 91–100](../../src/app/instrument_worker.cpp#L91-L100):

```cpp
while (!stop_requested_.load(std::memory_order_relaxed)) {
  const bool requested = apply_scope_requests();
  if (drain() > 0 || requested) {
    render();
  } else {
    std::this_thread::sleep_for(IDLE_PERIOD);
  }
}
```

`apply_scope_requests()`
([líneas 152–170](../../src/app/instrument_worker.cpp#L152-L170)) aplica lo
que pidió la GUI. Se dibuja también cuando hubo un pedido aunque no lleguen
muestras: por ejemplo, con el osciloscopio detenido y una escala nueva.

## Qué viaja por el enlace

`app::scope_link` ([`include/app/scope_link.h`](../../include/app/scope_link.h))
deriva de la plantilla `app::instrument_link<Ajustes, Cuadro>`
([`include/app/instrument_link.h`](../../include/app/instrument_link.h)),
que comparten los tres instrumentos: de ella vienen la configuración, el
rearme y los cuadros, y `scope_link` solo agrega lo propio del osciloscopio,
la autoescala. Tiene dos mecanismos, según qué se envía:

- **Valores**, de los que solo importa el más reciente (configuración,
  cuadros y propuestas de autoescala): van por un **búfer triple**.
- **Órdenes de una vez** (rearmar y autoescala): son banderas
  `std::atomic<bool>`.

| Qué | Dirección | Mecanismo | Funciones |
|---|---|---|---|
| Configuración | GUI → instrumentos | búfer triple | `request_settings()` → `take_settings()` |
| Rearmar | GUI → instrumentos | `atomic<bool>` | `request_rearm()` → `take_rearm()` |
| Pedir autoescala | GUI → instrumentos | `atomic<bool>` | `request_autoscale()` → `take_autoscale_request()` |
| Propuesta de autoescala | instrumentos → GUI | búfer triple | `publish_autoscale()` → `take_autoscale()` |
| Cuadros | instrumentos → GUI | búfer triple | `frame_slot()` + `publish_frame()` → `update_frame()` + `frame()` |

Cada flecha tiene **un solo productor y un solo consumidor**. Eso es lo que
permite hacerlo sin mutex.

## El búfer triple, paso a paso

Archivo: [`include/app/triple_buffer.h`](../../include/app/triple_buffer.h).

Hay **tres copias** del valor y cada una tiene un papel que va rotando:

- **back**: la llena el escritor; solo él la toca.
- **front**: la lee el lector; solo él la toca.
- **middle**: está en medio y no es de nadie.

```mermaid
flowchart LR
  E[Escritor llena back] -->|publish: back ↔ middle<br/>y marca 'nuevo'| M((middle))
  M -->|update: front ↔ middle<br/>si hay 'nuevo'| Lr[Lector lee front]
```

El único dato compartido es **un byte atómico**, `middle_`: los bits 0 y 1
guardan qué casilla es la del medio y el bit 2 dice si es nueva.

Publicar ([líneas 100–104](../../include/app/triple_buffer.h#L100-L104)):

```cpp
const std::uint8_t old =
    middle_.exchange(static_cast<std::uint8_t>(back_ | NEW_FLAG),
                     std::memory_order_acq_rel);
back_ = static_cast<std::uint8_t>(old & INDEX_MASK);
```

Leer ([líneas 128–136](../../include/app/triple_buffer.h#L128-L136)): si la
marca "nuevo" está puesta, se intercambian front y middle con otro
`exchange`.

**¿Por qué no hace falta mutex?** Cada hilo solo escribe o lee en **su**
casilla, y el intercambio entrega una casilla completa de un lado al otro en
una sola operación atómica. Nunca hay dos hilos tocando la misma casilla.

**¿Por qué `memory_order_acq_rel`?** El procesador puede reordenar
escrituras. Con la parte *release*, todo lo que el escritor puso en la
casilla queda visible **antes** que el índice nuevo. Con la parte *acquire*,
el lector que toma ese índice **ve** esos datos. Sin esto, el lector podría
ver el índice nuevo y datos viejos.

**¿Qué pasa con los cuadros intermedios?** Si el escritor publica tres veces
antes de que el lector mire, el lector recibe solo el último. Para una
pantalla eso es lo que se quiere.

## Las órdenes con `atomic<bool>`

[`include/app/instrument_link.h`](../../include/app/instrument_link.h)
(la autoescala hace lo mismo en
[`src/app/scope_link.cpp`](../../src/app/scope_link.cpp)):

```cpp
void request_rearm() noexcept {        // hilo GUI
  rearm_.store(true, std::memory_order_release);
}
bool take_rearm() noexcept {           // hilo de instrumentos
  return rearm_.exchange(false, std::memory_order_acquire);
}
```

`exchange(false)` **lee y limpia en un solo paso**. Si se hiciera
`if (rearm_) { rearm_ = false; ... }`, la GUI podría poner la bandera justo
entre la lectura y la limpieza, y esa orden se perdería.

## Cero copias del cuadro

El osciloscopio dibuja directamente en la casilla del escritor
([`instrument_worker.cpp`, líneas 129–139](../../src/app/instrument_worker.cpp#L129-L139)):

```cpp
if (instruments_.oscilloscope->render(scope_link_->frame_slot())) {
  scope_link_->publish_frame();
}
```

Si `render()` devuelve `false`, la casilla queda intacta y no se publica
nada. La GUI lee el cuadro en su propia casilla (`frame()`), sin copiarlo.

## Del clic a la pantalla

Ejemplo: el usuario cambia la escala horizontal.

1. `scope_controls` emite `settings_changed(s)`
   ([`scope_controls.cpp`, líneas 304–308](../../src/ui/scope_controls.cpp#L304-L308)).
2. `scope_panel::apply(s)` guarda la configuración, se la da a la pantalla y
   llama a `link->request_settings(s)`
   ([`scope_panel.cpp`, líneas 122–128](../../src/ui/scope_panel.cpp#L122-L128)).
3. En su siguiente paso (máximo 5 ms después), el hilo de instrumentos llama
   a `take_settings()` y `configure(s)`, y dibuja un cuadro nuevo.
4. El cuadro se publica; el `QTimer` de `scope_view` lo toma en menos de
   33 ms y repinta.

La autoescala es igual pero de ida y vuelta: el botón pone la bandera, el
hilo de instrumentos llama a `autoscale()` y publica la propuesta, y el panel
la busca cada 50 ms, la aplica y la muestra en los controles
([`scope_panel.cpp`, líneas 103–111](../../src/ui/scope_panel.cpp#L103-L111)).

## Qué se responde en la defensa

- **¿Hay mutex?** No. Valores por búfer triple, órdenes por `atomic<bool>`,
  muestras por la `frame_queue` (SPSC de M0).
- **¿Quién llama al osciloscopio?** Solo el hilo de instrumentos.
- **¿Puede la GUI frenar al audio o a los instrumentos?** No: ningún hilo
  espera a otro.
- **¿Se pierden cuadros?** Los intermedios sí, a propósito; la pantalla
  siempre muestra el más reciente. Las **muestras** no se pierden nunca.
