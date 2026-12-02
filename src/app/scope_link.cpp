/* Enlace del osciloscopio entre la GUI y el hilo de los instrumentos:
 * configuración y órdenes de la GUI hacia el osciloscopio, y cuadros y
 * propuestas de autoescala de vuelta, sin mutex.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos son síncronos y solo los toca su hilo
 * (CON-3); la GUI no puede llamarlos directamente, así que se comunica con
 * ese hilo por búferes triples y banderas atómicas (M1-07, M1-08).
 */

/**
 * @file scope_link.cpp
 * @brief Implementation of the GUI <-> oscilloscope link.
 *
 * @details
 * Memory ordering of the flags: the GUI sets a flag with release and the
 * instrument thread consumes it with an acquire exchange.  The flags carry
 * no data, so relaxed would also be correct; acquire/release just keeps
 * "the order arrived" after anything the GUI did before sending it, which
 * is the intuitive reading.
 */

#include "app/scope_link.h"

namespace app {

/**
 * @brief Copies the settings into the writer slot and publishes them.
 *
 * @details
 * The copy may allocate only the first time (scope_settings has no
 * vectors, so in practice never).  Runs on the GUI thread.
 *
 * @param settings  The settings to apply.
 */
void scope_link::request_settings(const instruments::scope_settings& settings) {
  settings_.write(settings);
}

/// @brief Sets the rearm flag (GUI thread).
void scope_link::request_rearm() noexcept {
  rearm_.store(true, std::memory_order_release);
}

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
 * @brief Takes the newest frame (GUI thread).
 * @return True if frame() changed.
 */
bool scope_link::update_frame() noexcept {
  return frames_.update();
}

/**
 * @brief Takes the newest settings (instrument thread).
 * @param settings  Receives them when the function returns true.
 * @return True if the GUI sent settings since the last call.
 */
bool scope_link::take_settings(instruments::scope_settings& settings) {
  if (!settings_.update()) {
    return false;
  }
  settings = settings_.read_buffer();
  return true;
}

/**
 * @brief Reads and clears the rearm flag in one atomic step (instrument
 *        thread).
 * @return True if a rearm was requested.
 */
bool scope_link::take_rearm() noexcept {
  return rearm_.exchange(false, std::memory_order_acquire);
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
