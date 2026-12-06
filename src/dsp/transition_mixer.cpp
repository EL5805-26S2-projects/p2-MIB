/* Mezclador de transiciones de configuración DSP.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: compartir la rampa de crossfade entre adaptadores de etapas.
 */

#include "dsp/transition_mixer.h"

#include <cmath>

namespace dsp {

void transition_mixer::prepare(std::size_t sample_rate) noexcept {
  length_ = std::max<std::size_t>(
      1, static_cast<std::size_t>(std::ceil(seconds_ * sample_rate)));
  reset();
}

void transition_mixer::reset(float value) noexcept {
  remaining_ = 0;
  position_ = std::clamp(value, 0.0F, 1.0F);
  increment_ = 0.0F;
}

void transition_mixer::start() noexcept {
  start(0.0F, 1.0F);
}

void transition_mixer::start(float from, float to) noexcept {
  remaining_ = length_;
  position_ = std::clamp(from, 0.0F, 1.0F);
  increment_ =
      (std::clamp(to, 0.0F, 1.0F) - position_) / static_cast<float>(length_);
}

float transition_mixer::next() noexcept {
  if (remaining_ == 0) {
    return 1.0F;
  }
  position_ = std::clamp(position_ + increment_, 0.0F, 1.0F);
  --remaining_;
  return position_;
}

}  // namespace dsp
