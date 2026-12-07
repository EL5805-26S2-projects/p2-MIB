/* Implementación del adaptador de filtro de red suavizado.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: cambiar configuración con crossfade y estado de filtros paralelo.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_hum_filter.cpp
 * @brief Implementation of the click-free hum filter of route B.
 */

#include "dsp/smoothed_hum_filter.h"

#include <algorithm>
#include <cmath>

namespace dsp {

/**
 * @brief Prepares both copies with the current frequency and bandwidth.
 * @param rate        Sampling rate in Hz.
 * @param block_size  Largest block of the stream.
 * @throws std::invalid_argument for an empty stream geometry.
 */
void smoothed_hum_filter::on_prepare(std::size_t rate, std::size_t block_size) {
  stage_.prepare(rate, block_size,
                 [this](hum_filter<float>& copy) { apply(copy); });
}

/// @brief Clears both copies and leaves no ramp in progress.
void smoothed_hum_filter::reset() {
  stage_.reset([this](hum_filter<float>& copy) { apply(copy); });
}

void smoothed_hum_filter::set_enabled(bool enabled) noexcept {
  stage_.set_enabled(enabled);
}

bool smoothed_hum_filter::is_enabled() const noexcept {
  return stage_.is_enabled();
}

/**
 * @brief Stores the new frequency and asks for a crossfade if it changed.
 *
 * The value is stored before request_change() so the audio thread reads it
 * once it sees the new revision.
 */
void smoothed_hum_filter::set_target_frequency(float hz) {
  if (!std::isfinite(hz)) {
    return;
  }
  const float clamped = std::clamp(hz, HUM_FILTER_MIN_HZ, HUM_FILTER_MAX_HZ);
  if (frequency_.exchange(clamped) != clamped) {
    stage_.request_change();
  }
}

/// @brief Same as set_target_frequency(), for the notch bandwidth.
void smoothed_hum_filter::set_bandwidth_hz(float hz) {
  if (!std::isfinite(hz)) {
    return;
  }
  const float clamped =
      std::clamp(hz, HUM_FILTER_MIN_BANDWIDTH_HZ, HUM_FILTER_MAX_BANDWIDTH_HZ);
  if (bandwidth_.exchange(clamped) != clamped) {
    stage_.request_change();
  }
}

/**
 * @brief Processes one block through the crossfaded pair.
 *
 * Runs in the audio thread; apply() is called only when a change starts.
 */
void smoothed_hum_filter::process(std::span<const float> in,
                                  std::span<float> out) {
  stage_.process(in, out, [this](hum_filter<float>& copy) { apply(copy); });
}

/**
 * @brief Writes the requested parameters into one copy of the filter.
 * @param stage  Copy to configure; it recomputes its coefficients.
 */
void smoothed_hum_filter::apply(hum_filter<float>& stage) const {
  stage.set_target_frequency(frequency_.load(std::memory_order_relaxed));
  stage.set_bandwidth_hz(bandwidth_.load(std::memory_order_relaxed));
}

}  // namespace dsp
