/* Enlace del osciloscopio entre la GUI y el hilo de los instrumentos:
 * configuración y órdenes de la GUI hacia el osciloscopio, y cuadros y
 * propuestas de autoescala de vuelta, sin mutex.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos son síncronos y solo los toca su hilo
 * (CON-3); la GUI no puede llamarlos directamente, así que se comunica con
 * ese hilo por búferes triples y banderas atómicas (M1-07, M1-08).
 *
 * Modificación: quedan solo las funciones de la autoescala; los ajustes,
 * el rearme y los cuadros vienen de app::instrument_link.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación con instrument_link.
 */

/**
 * @file scope_link.cpp
 * @brief Implementation of the GUI <-> oscilloscope link.
 *
 * @details
 * Only the autoscale lives here; settings, rearm and frames are the
 * inline members of app::instrument_link.
 *
 * Memory ordering of the flag: the GUI sets it with release and the
 * instrument thread consumes it with an acquire exchange.  The flag carries
 * no data, so relaxed would also be correct; acquire/release just keeps
 * "the order arrived" after anything the GUI did before sending it, which
 * is the intuitive reading.
 */

#include "app/scope_link.h"

namespace app {

/// @brief Sets the autoscale flag (GUI thread).
void scope_link::request_autoscale() noexcept {
  autoscale_.store(true, std::memory_order_release);
}

/**
 * @brief Takes the newest proposal (GUI thread).
 * @param proposal  Receives it when the function returns true.
 * @return True if a new proposal arrived since the last call.
 */
bool scope_link::take_autoscale(instruments::scope_settings& proposal) {
  if (!proposal_.update()) {
    return false;
  }
  proposal = proposal_.read_buffer();
  return true;
}

/**
 * @brief Reads and clears the autoscale flag in one atomic step
 *        (instrument thread).
 * @return True if an autoscale was requested.
 */
bool scope_link::take_autoscale_request() noexcept {
  return autoscale_.exchange(false, std::memory_order_acquire);
}

/**
 * @brief Publishes an autoscale proposal (instrument thread).
 * @param proposal  The proposal.
 */
void scope_link::publish_autoscale(
    const instruments::scope_settings& proposal) {
  proposal_.write(proposal);
}

}  // namespace app
