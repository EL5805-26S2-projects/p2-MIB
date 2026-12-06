/* Implementación del adaptador de volumen suavizado.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: crossfade fijo y sin asignaciones para cambios de ganancia.
 */

#include "dsp/smoothed_volume.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dsp {

void smoothed_volume::on_prepare(std::size_t rate, std::size_t block_size) {
  if (rate == 0 || block_size == 0) {
    throw std::invalid_argument("smoothed_volume: invalid stream geometry");
  }
  transition_.prepare(rate);
  bypass_transition_.prepare(rate);
  for (std::size_t i = 0; i < stages_.size(); ++i) {
    stages_[i].prepare(rate, block_size);
    stages_[i].set_gain_db(gain_db_.load());
    stages_[i].set_enabled(true);
    scratch_[i].resize(block_size);
  }
  active_ = 0;
  candidate_ = 1;
  applied_revision_ = revision_.load(std::memory_order_relaxed);
  wet_ = enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  wet_target_ = wet_;
}

void smoothed_volume::reset() {
  for (auto& stage : stages_) {
    stage.reset();
    stage.set_gain_db(gain_db_.load(std::memory_order_relaxed));
    stage.set_enabled(true);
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

void smoothed_volume::set_gain_db(float db) {
  if (!std::isfinite(db))
    return;
  const float clamped = std::clamp(db, VOLUME_MIN_DB, VOLUME_MAX_DB);
  if (gain_db_.exchange(clamped) != clamped) {
    revision_.fetch_add(1, std::memory_order_release);
  }
}

void smoothed_volume::set_enabled(bool enabled) noexcept {
  enabled_.store(enabled, std::memory_order_relaxed);
}

bool smoothed_volume::is_enabled() const noexcept {
  return enabled_.load(std::memory_order_relaxed);
}

void smoothed_volume::process(std::span<const float> in, std::span<float> out) {
  if (revision_.load(std::memory_order_acquire) != applied_revision_ &&
      !transition_.active()) {
    candidate_ = 1 - active_;
    stages_[candidate_].set_gain_db(gain_db_.load());
    applied_revision_ = revision_.load(std::memory_order_acquire);
    transition_.start();
  }
  for (std::size_t i = 0; i < stages_.size(); ++i) {
    stages_[i].process(in, std::span<float>(scratch_[i].data(), in.size()));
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
