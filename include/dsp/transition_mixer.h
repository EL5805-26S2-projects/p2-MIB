/* Mezcla lineal acotada para transiciones entre configuraciones DSP.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: suavizar cambios de ruta sin reservar memoria en el callback.
 */

#ifndef DSP_TRANSITION_MIXER_H
#define DSP_TRANSITION_MIXER_H

#include <algorithm>
#include <cstddef>

namespace dsp {

/// Sample ramp used to crossfade between already prepared DSP states.
class transition_mixer {
 public:
  explicit transition_mixer(double seconds = 0.020) noexcept
      : seconds_(seconds) {}

  void prepare(std::size_t sample_rate) noexcept;
  void reset(float value = 1.0F) noexcept;
  void start() noexcept;
  void start(float from, float to) noexcept;
  [[nodiscard]] float next() noexcept;
  [[nodiscard]] bool active() const noexcept {
    return remaining_ > 0;
  }

 private:
  double seconds_;
  std::size_t length_{1};
  std::size_t remaining_{0};
  float position_{1.0F};
  float increment_{0.0F};
};

}  // namespace dsp

#endif  // DSP_TRANSITION_MIXER_H
