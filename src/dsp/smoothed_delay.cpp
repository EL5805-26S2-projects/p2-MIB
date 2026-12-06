/* Adaptador suavizado para la línea de retardo existente.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: crossfade de estados para evitar saltos audibles al reconfigurar.
 */

#include "dsp/smoothed_delay.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dsp {

void smoothed_delay::on_prepare(std::size_t rate, std::size_t block_size) {
  if (rate == 0 || block_size == 0) {
    throw std::invalid_argument("smoothed_delay: invalid stream geometry");
  }
  for (std::size_t i = 0; i < lines_.size(); ++i) {
    lines_[i].prepare(rate, block_size);
    lines_[i].set_delay_ms(requested_delay_ms_.load());
    lines_[i].set_alpha(requested_alpha_.load());
    lines_[i].set_mode(requested_mode_.load());
    lines_[i].set_enabled(true);
    scratch_[i].resize(block_size);
  }
  transition_.prepare(rate);
  active_ = 0;
  candidate_ = 1;
  applied_revision_ = revision_.load(std::memory_order_acquire);
  wet_ = enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  wet_target_ = wet_;
  wet_remaining_ = 0;
}

void smoothed_delay::reset() {
  for (auto& line : lines_) {
    line.reset();
    line.set_delay_ms(requested_delay_ms_.load(std::memory_order_relaxed));
    line.set_alpha(requested_alpha_.load(std::memory_order_relaxed));
    line.set_mode(requested_mode_.load(std::memory_order_relaxed));
    line.set_enabled(true);
  }
  transition_ = transition_mixer{};
  transition_.prepare(sample_rate());
  active_ = 0;
  candidate_ = 1;
  applied_revision_ = revision_.load(std::memory_order_relaxed);
  wet_ = enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  wet_target_ = wet_;
  wet_remaining_ = 0;
}

void smoothed_delay::set_delay_ms(float value) {
  if (!std::isfinite(value))
    return;
  const float clamped = std::clamp(value, DELAY_MIN_MS, DELAY_MAX_MS);
  if (requested_delay_ms_.exchange(clamped) != clamped) {
    revision_.fetch_add(1, std::memory_order_release);
  }
}

void smoothed_delay::set_alpha(float value) {
  if (!std::isfinite(value))
    return;
  const float clamped = std::clamp(value, DELAY_ALPHA_MIN, DELAY_ALPHA_MAX);
  if (requested_alpha_.exchange(clamped) != clamped) {
    revision_.fetch_add(1, std::memory_order_release);
  }
}

void smoothed_delay::set_mode(delay_mode value) noexcept {
  if (requested_mode_.exchange(value) != value) {
    revision_.fetch_add(1, std::memory_order_release);
  }
}

void smoothed_delay::set_enabled(bool value) noexcept {
  enabled_.store(value, std::memory_order_relaxed);
}

bool smoothed_delay::is_enabled() const noexcept {
  return enabled_.load(std::memory_order_relaxed);
}

void smoothed_delay::begin_transition() {
  candidate_ = 1 - active_;
  lines_[candidate_].set_delay_ms(requested_delay_ms_.load());
  lines_[candidate_].set_alpha(requested_alpha_.load());
  lines_[candidate_].set_mode(requested_mode_.load());
  applied_revision_ = revision_.load(std::memory_order_acquire);
  transition_.start();
}

void smoothed_delay::process(std::span<const float> in, std::span<float> out) {
  if (revision_.load(std::memory_order_acquire) != applied_revision_ &&
      !transition_.active()) {
    begin_transition();
  }
  lines_[0].process(in, std::span<float>(scratch_[0].data(), in.size()));
  lines_[1].process(in, std::span<float>(scratch_[1].data(), in.size()));

  const float desired_wet =
      enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
  if (desired_wet != wet_target_) {
    wet_target_ = desired_wet;
    wet_remaining_ = std::max<std::size_t>(1, sample_rate() / 50);
    wet_step_ = (wet_target_ - wet_) / static_cast<float>(wet_remaining_);
  }

  for (std::size_t i = 0; i < in.size(); ++i) {
    const float blend = transition_.active() ? transition_.next() : 1.0F;
    if (!transition_.active() && candidate_ != active_) {
      active_ = candidate_;
    }
    const float effected =
        scratch_[active_][i] +
        blend * (scratch_[candidate_][i] - scratch_[active_][i]);
    if (wet_remaining_ > 0) {
      wet_ += wet_step_;
      if (--wet_remaining_ == 0)
        wet_ = wet_target_;
    }
    out[i] = in[i] + wet_ * (effected - in[i]);
  }
}

}  // namespace dsp
