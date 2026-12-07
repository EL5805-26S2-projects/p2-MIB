/* Implementación del adaptador de volumen suavizado.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: crossfade fijo y sin asignaciones para cambios de ganancia.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_volume.cpp
 * @brief Implementation of the click-free volume stage of route B.
 */

#include "dsp/smoothed_volume.h"

#include <algorithm>
#include <cmath>

namespace dsp {

/**
 * @brief Prepares both copies with the current gain.
 * @param rate        Sampling rate in Hz.
 * @param block_size  Largest block of the stream.
 * @throws std::invalid_argument for an empty stream geometry.
 */
void smoothed_volume::on_prepare(std::size_t rate, std::size_t block_size) {
  stage_.prepare(rate, block_size,
                 [this](volume<float>& copy) { apply(copy); });
}

/// @brief Clears both copies and leaves no ramp in progress.
void smoothed_volume::reset() {
  stage_.reset([this](volume<float>& copy) { apply(copy); });
}

/**
 * @brief Stores the new gain and asks for a crossfade if it changed.
 *
 * The gain is stored before request_change() so the audio thread reads it
 * once it sees the new revision.
 */
void smoothed_volume::set_gain_db(float db) {
  if (!std::isfinite(db)) {
    return;
  }
  const float clamped = std::clamp(db, VOLUME_MIN_DB, VOLUME_MAX_DB);
  if (gain_db_.exchange(clamped) != clamped) {
    stage_.request_change();
  }
}

void smoothed_volume::set_enabled(bool enabled) noexcept {
  stage_.set_enabled(enabled);
}

bool smoothed_volume::is_enabled() const noexcept {
  return stage_.is_enabled();
}

/**
 * @brief Processes one block through the crossfaded pair.
 *
 * Runs in the audio thread; apply() is called only when a change starts.
 */
void smoothed_volume::process(std::span<const float> in, std::span<float> out) {
  stage_.process(in, out, [this](volume<float>& copy) { apply(copy); });
}

/**
 * @brief Writes the requested gain into one copy of the volume stage.
 * @param stage  Copy to configure.
 */
void smoothed_volume::apply(volume<float>& stage) const {
  stage.set_gain_db(gain_db_.load(std::memory_order_relaxed));
}

}  // namespace dsp
