/* Adaptador de ecualizador con crossfade entre curvas configuradas.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: suavizar cambios de las diez ganancias y el bypass.
 */

#ifndef DSP_SMOOTHED_EQUALIZER_H
#define DSP_SMOOTHED_EQUALIZER_H

#include <array>
#include <atomic>
#include <vector>

#include "core/audio_processor.h"
#include "dsp/equalizer.h"
#include "dsp/transition_mixer.h"

namespace dsp {

class smoothed_equalizer final : public audio_processor<float> {
 public:
  void process(std::span<const float> in, std::span<float> out) override;
  void reset() override;
  void set_enabled(bool enabled) noexcept;
  [[nodiscard]] bool is_enabled() const noexcept;
  void set_band_gain_db(std::size_t band, float gain_db);
  [[nodiscard]] float get_band_gain_db(std::size_t band) const;

 protected:
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  std::array<equalizer<float>, 2> stages_;
  std::array<std::vector<float>, 2> scratch_;
  std::array<std::atomic<float>, EQ_NUM_BANDS> gains_{};
  std::atomic<bool> enabled_{false};
  std::atomic<unsigned> revision_{0};
  unsigned applied_revision_{0};
  std::size_t active_{0};
  std::size_t candidate_{1};
  transition_mixer transition_;
  transition_mixer bypass_transition_;
  float wet_{0.0F};
  float wet_target_{0.0F};
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_EQUALIZER_H
