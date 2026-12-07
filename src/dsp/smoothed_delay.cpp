/* Adaptador suavizado para la línea de retardo existente.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: crossfade de estados para evitar saltos audibles al reconfigurar.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_delay.cpp
 * @brief Implementation of the click-free delay line of route B.
 */

#include "dsp/smoothed_delay.h"

#include <algorithm>
#include <cmath>

namespace dsp {

/**
 * @brief Prepares both delay lines with the current parameters.
 * @param rate        Sampling rate in Hz.
 * @param block_size  Largest block of the stream.
 * @throws std::invalid_argument for an empty stream geometry.
 */
void smoothed_delay::on_prepare(std::size_t rate, std::size_t block_size) {
  stage_.prepare(rate, block_size,
                 [this](delay_line<float>& copy) { apply(copy); });
}

/// @brief Clears both delay buffers and leaves no ramp in progress.
void smoothed_delay::reset() {
  stage_.reset([this](delay_line<float>& copy) { apply(copy); });
}

/**
 * @brief Stores the new delay and asks for a crossfade if it changed.
 *
 * The value is stored before request_change() so the audio thread reads it
 * once it sees the new revision.
 */
void smoothed_delay::set_delay_ms(float value) {
  if (!std::isfinite(value)) {
    return;
  }
  const float clamped = std::clamp(value, DELAY_MIN_MS, DELAY_MAX_MS);
  if (delay_ms_.exchange(clamped) != clamped) {
    stage_.request_change();
  }
}

/// @brief Same as set_delay_ms(), for alpha.
void smoothed_delay::set_alpha(float value) {
  if (!std::isfinite(value)) {
    return;
  }
  const float clamped = std::clamp(value, DELAY_ALPHA_MIN, DELAY_ALPHA_MAX);
  if (alpha_.exchange(clamped) != clamped) {
    stage_.request_change();
  }
}

/// @brief Same as set_delay_ms(), for the echo/rebound mode.
void smoothed_delay::set_mode(delay_mode value) noexcept {
  if (mode_.exchange(value) != value) {
    stage_.request_change();
  }
}

void smoothed_delay::set_enabled(bool value) noexcept {
  stage_.set_enabled(value);
}

bool smoothed_delay::is_enabled() const noexcept {
  return stage_.is_enabled();
}

/**
 * @brief Processes one block through the crossfaded pair.
 *
 * Runs in the audio thread; apply() is called only when a change starts.
 */
void smoothed_delay::process(std::span<const float> in, std::span<float> out) {
  stage_.process(in, out, [this](delay_line<float>& copy) { apply(copy); });
}

/**
 * @brief Writes the requested parameters into one delay line.
 * @param stage  Copy to configure; it keeps its buffer contents.
 */
void smoothed_delay::apply(delay_line<float>& stage) const {
  stage.set_delay_ms(delay_ms_.load(std::memory_order_relaxed));
  stage.set_alpha(alpha_.load(std::memory_order_relaxed));
  stage.set_mode(mode_.load(std::memory_order_relaxed));
}

}  // namespace dsp
