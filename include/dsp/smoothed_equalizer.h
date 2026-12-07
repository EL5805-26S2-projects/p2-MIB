/* Adaptador de ecualizador con crossfade entre curvas configuradas.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: suavizar cambios de las diez ganancias y el bypass.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage; se agregan comentarios Doxygen.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_equalizer.h
 * @brief Ten-band equalizer of route B that changes its gains without
 *        clicks.
 */

#ifndef DSP_SMOOTHED_EQUALIZER_H
#define DSP_SMOOTHED_EQUALIZER_H

#include <array>
#include <atomic>

#include "core/audio_processor.h"
#include "dsp/crossfaded_stage.h"
#include "dsp/equalizer.h"

namespace dsp {

/**
 * @class smoothed_equalizer
 * @brief Route-B stage that wraps dsp::equalizer in a crossfaded_stage.
 *
 * The GUI stores the gain of each band in an atomic; the audio thread
 * writes the whole curve into the candidate copy and crossfades to it in
 * 20 ms.  Enabling or disabling ramps in 20 ms too.  Starts disabled with
 * every band at 0 dB.
 */
class smoothed_equalizer final : public audio_processor<float> {
 public:
  /// @brief Processes one block (audio thread, no allocation).
  void process(std::span<const float> in, std::span<float> out) override;
  /// @brief Clears the filter state and applies the current curve.
  void reset() override;

  /// @brief Enables or disables the equalizer with a ramp (GUI thread).
  void set_enabled(bool enabled) noexcept;
  /// @brief Whether the equalizer is enabled, as last requested.
  [[nodiscard]] bool is_enabled() const noexcept;

  /**
   * @brief Requests a new gain for one band (GUI thread).
   * @param band     Band index in [0, EQ_NUM_BANDS); others are ignored.
   * @param gain_db  Gain in dB, clamped to [EQ_GAIN_MIN_DB, EQ_GAIN_MAX_DB].
   *                 Non-finite values are ignored.
   */
  void set_band_gain_db(std::size_t band, float gain_db);

  /**
   * @brief Requested gain of one band, in dB.
   * @return 0 for a band outside [0, EQ_NUM_BANDS).
   */
  [[nodiscard]] float get_band_gain_db(std::size_t band) const;

 protected:
  /// @brief Prepares both copies of the equalizer (outside audio thread).
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  /// @brief Writes the ten requested gains into one copy.
  void apply(equalizer<float>& stage) const;

  crossfaded_stage<equalizer<float>> stage_;              ///< Copies and ramps.
  std::array<std::atomic<float>, EQ_NUM_BANDS> gains_{};  ///< Gains in dB.
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_EQUALIZER_H
