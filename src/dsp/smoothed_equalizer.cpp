/* Implementación del adaptador de ecualizador suavizado.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: transiciones sin salto entre curvas ecualizadas.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_equalizer.cpp
 * @brief Implementation of the click-free equalizer of route B.
 */

#include "dsp/smoothed_equalizer.h"

#include <algorithm>
#include <cmath>

namespace dsp {

/**
 * @brief Prepares both copies with the current curve.
 * @param rate        Sampling rate in Hz.
 * @param block_size  Largest block of the stream.
 * @throws std::invalid_argument for an empty stream geometry.
 */
void smoothed_equalizer::on_prepare(std::size_t rate, std::size_t block_size) {
  stage_.prepare(rate, block_size,
                 [this](equalizer<float>& copy) { apply(copy); });
}

/// @brief Clears both copies and leaves no ramp in progress.
void smoothed_equalizer::reset() {
  stage_.reset([this](equalizer<float>& copy) { apply(copy); });
}

void smoothed_equalizer::set_enabled(bool enabled) noexcept {
  stage_.set_enabled(enabled);
}

bool smoothed_equalizer::is_enabled() const noexcept {
  return stage_.is_enabled();
}

/**
 * @brief Stores the new gain of one band and asks for a crossfade if it
 *        changed.
 *
 * The gain is stored before request_change() so the audio thread reads it
 * once it sees the new revision.
 */
void smoothed_equalizer::set_band_gain_db(std::size_t band, float db) {
  if (band >= EQ_NUM_BANDS || !std::isfinite(db)) {
    return;
  }
  const float clamped = std::clamp(db, EQ_GAIN_MIN_DB, EQ_GAIN_MAX_DB);
  if (gains_[band].exchange(clamped) != clamped) {
    stage_.request_change();
  }
}

float smoothed_equalizer::get_band_gain_db(std::size_t band) const {
  if (band >= EQ_NUM_BANDS) {
    return 0.0F;
  }
  return gains_[band].load(std::memory_order_relaxed);
}

/**
 * @brief Processes one block through the crossfaded pair.
 *
 * Runs in the audio thread; apply() is called only when a change starts.
 */
void smoothed_equalizer::process(std::span<const float> in,
                                 std::span<float> out) {
  stage_.process(in, out, [this](equalizer<float>& copy) { apply(copy); });
}

/**
 * @brief Writes the ten requested gains into one copy of the equalizer.
 * @param stage  Copy to configure; it recomputes the affected sections.
 */
void smoothed_equalizer::apply(equalizer<float>& stage) const {
  for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
    stage.set_band_gain_db(band, gains_[band].load(std::memory_order_relaxed));
  }
}

}  // namespace dsp
