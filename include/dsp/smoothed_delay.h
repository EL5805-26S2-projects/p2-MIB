/* Adaptador de línea de retardo con doble estado y crossfade.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: suavizar cambios de modo, retardo, alpha y bypass en la ruta B.
 */

#ifndef DSP_SMOOTHED_DELAY_H
#define DSP_SMOOTHED_DELAY_H

#include <array>
#include <atomic>
#include <vector>

#include "core/audio_processor.h"
#include "dsp/delay_line.h"
#include "dsp/transition_mixer.h"

namespace dsp {

/// Delay-line adapter that crossfades prepared states on parameter changes.
class smoothed_delay final : public audio_processor<float> {
 public:
  void process(std::span<const float> in, std::span<float> out) override;
  void reset() override;

  void set_delay_ms(float delay_ms);
  void set_alpha(float alpha);
  void set_mode(delay_mode mode) noexcept;
  void set_enabled(bool enabled) noexcept;
  [[nodiscard]] bool is_enabled() const noexcept;

 protected:
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  void begin_transition();

  std::array<delay_line<float>, 2> lines_;
  std::array<std::vector<float>, 2> scratch_;
  std::atomic<float> requested_delay_ms_{250.0F};
  std::atomic<float> requested_alpha_{0.5F};
  std::atomic<delay_mode> requested_mode_{delay_mode::rebound};
  std::atomic<bool> enabled_{false};
  std::atomic<unsigned> revision_{0};
  unsigned applied_revision_{0};
  std::size_t active_{0};
  std::size_t candidate_{1};
  transition_mixer transition_;
  float wet_{0.0F};
  float wet_target_{0.0F};
  float wet_step_{0.0F};
  std::size_t wet_remaining_{0};
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_DELAY_H
