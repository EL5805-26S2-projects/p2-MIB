/* Adaptador de volumen con transición entre ganancias preparadas.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: evitar clics de ganancia reutilizando dsp::volume en ambos estados.
 */

#ifndef DSP_SMOOTHED_VOLUME_H
#define DSP_SMOOTHED_VOLUME_H

#include <array>
#include <atomic>
#include <vector>

#include "core/audio_processor.h"
#include "dsp/transition_mixer.h"
#include "dsp/volume.h"

namespace dsp {

class smoothed_volume final : public audio_processor<float> {
 public:
  void process(std::span<const float> in, std::span<float> out) override;
  void reset() override;
  void set_gain_db(float db);
  void set_enabled(bool enabled) noexcept;
  [[nodiscard]] bool is_enabled() const noexcept;

 protected:
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  std::array<volume<float>, 2> stages_;
  std::array<std::vector<float>, 2> scratch_;
  std::atomic<float> gain_db_{VOLUME_DEFAULT_DB};
  std::atomic<bool> enabled_{true};
  std::atomic<unsigned> revision_{0};
  unsigned applied_revision_{0};
  std::size_t active_{0};
  std::size_t candidate_{1};
  transition_mixer transition_{0.010};
  transition_mixer bypass_transition_{0.020};
  float wet_{1.0F};
  float wet_target_{1.0F};
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_VOLUME_H
