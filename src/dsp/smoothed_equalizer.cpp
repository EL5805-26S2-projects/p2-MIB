/* Implementación del adaptador de ecualizador suavizado.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: transiciones sin salto entre curvas ecualizadas.
 */

#include "dsp/smoothed_equalizer.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dsp {

void smoothed_equalizer::on_prepare(std::size_t rate, std::size_t block_size) {
  if (rate == 0 || block_size == 0) {
    throw std::invalid_argument("smoothed_equalizer: invalid stream geometry");
  }
  transition_.prepare(rate);
  bypass_transition_.prepare(rate);
  for (std::size_t index = 0; index < stages_.size(); ++index) {
    stages_[index].prepare(rate, block_size);
    stages_[index].set_enabled(true);
    for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
      stages_[index].set_band_gain_db(band, gains_[band].load());
    }
    scratch_[index].resize(block_size);
  }
  active_ = 0;
  candidate_ = 1;
  applied_revision_ = revision_.load(std::memory_order_relaxed);
  wet_ = enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  wet_target_ = wet_;
  transition_.reset();
  bypass_transition_.reset(wet_);
}

void smoothed_equalizer::reset() {
  for (auto& stage : stages_) {
    stage.reset();
    stage.set_enabled(true);
    for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
      stage.set_band_gain_db(band,
                             gains_[band].load(std::memory_order_relaxed));
    }
  }
  transition_.prepare(sample_rate());
  bypass_transition_.prepare(sample_rate());
  active_ = 0;
  candidate_ = 1;
  applied_revision_ = revision_.load(std::memory_order_relaxed);
  wet_ = enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  wet_target_ = wet_;
  transition_.reset();
  bypass_transition_.reset(wet_);
}

void smoothed_equalizer::set_enabled(bool enabled) noexcept {
  enabled_.store(enabled, std::memory_order_relaxed);
}

bool smoothed_equalizer::is_enabled() const noexcept {
  return enabled_.load(std::memory_order_relaxed);
}

void smoothed_equalizer::set_band_gain_db(std::size_t band, float db) {
  if (band >= EQ_NUM_BANDS || !std::isfinite(db))
    return;
  const float clamped = std::clamp(db, EQ_GAIN_MIN_DB, EQ_GAIN_MAX_DB);
  if (gains_[band].exchange(clamped) != clamped) {
    revision_.fetch_add(1, std::memory_order_release);
  }
}

float smoothed_equalizer::get_band_gain_db(std::size_t band) const {
  if (band >= EQ_NUM_BANDS)
    return 0.0F;
  return gains_[band].load(std::memory_order_relaxed);
}

void smoothed_equalizer::process(std::span<const float> in,
                                 std::span<float> out) {
  if (revision_.load(std::memory_order_acquire) != applied_revision_ &&
      !transition_.active()) {
    candidate_ = 1 - active_;
    for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
      stages_[candidate_].set_band_gain_db(
          band, gains_[band].load(std::memory_order_relaxed));
    }
    applied_revision_ = revision_.load(std::memory_order_acquire);
    transition_.start();
  }
  for (std::size_t index = 0; index < stages_.size(); ++index) {
    stages_[index].process(in,
                           std::span<float>(scratch_[index].data(), in.size()));
  }
  const float requested_wet =
      enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  if (requested_wet != wet_target_) {
    wet_target_ = requested_wet;
    bypass_transition_.start(wet_, wet_target_);
  }
  for (std::size_t i = 0; i < in.size(); ++i) {
    const float blend = transition_.active() ? transition_.next() : 1.0F;
    if (!transition_.active())
      active_ = candidate_;
    const float processed =
        scratch_[active_][i] +
        blend * (scratch_[candidate_][i] - scratch_[active_][i]);
    if (bypass_transition_.active())
      wet_ = bypass_transition_.next();
    else
      wet_ = wet_target_;
    out[i] = in[i] + wet_ * (processed - in[i]);
  }
}

}  // namespace dsp
