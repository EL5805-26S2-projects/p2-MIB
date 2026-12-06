/* Adaptador de filtro de red con crossfade al cambiar sus coeficientes.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: reconfigurar frecuencia y ancho sin reinicio audible del estado.
 */

#ifndef DSP_SMOOTHED_HUM_FILTER_H
#define DSP_SMOOTHED_HUM_FILTER_H

#include <array>
#include <atomic>
#include <vector>

#include "core/audio_processor.h"
#include "dsp/hum_filter.h"
#include "dsp/transition_mixer.h"

namespace dsp {

class smoothed_hum_filter final : public audio_processor<float> {
 public:
  void process(std::span<const float> in, std::span<float> out) override;
  void reset() override;
  void set_enabled(bool enabled) noexcept;
  [[nodiscard]] bool is_enabled() const noexcept;
  void set_target_frequency(float hz);
  void set_bandwidth_hz(float hz);

 protected:
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  std::array<hum_filter<float>, 2> stages_;
  std::array<std::vector<float>, 2> scratch_;
  std::atomic<float> frequency_{HUM_FILTER_DEFAULT_HZ};
  std::atomic<float> bandwidth_{HUM_FILTER_DEFAULT_BANDWIDTH_HZ};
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

#endif  // DSP_SMOOTHED_HUM_FILTER_H
