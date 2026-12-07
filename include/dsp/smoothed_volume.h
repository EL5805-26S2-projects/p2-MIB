/* Adaptador de volumen con transición entre ganancias preparadas.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: evitar clics de ganancia reutilizando dsp::volume en ambos estados.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage; se agregan comentarios Doxygen.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_volume.h
 * @brief Volume stage of route B that changes its gain without clicks.
 */

#ifndef DSP_SMOOTHED_VOLUME_H
#define DSP_SMOOTHED_VOLUME_H

#include <atomic>

#include "core/audio_processor.h"
#include "dsp/crossfaded_stage.h"
#include "dsp/volume.h"

namespace dsp {

/**
 * @class smoothed_volume
 * @brief Route-B stage that wraps dsp::volume in a crossfaded_stage.
 *
 * A gain change crossfades in 10 ms; enabling or disabling ramps in 20 ms.
 * Unlike the other stages of the route it starts enabled, at
 * VOLUME_DEFAULT_DB.
 */
class smoothed_volume final : public audio_processor<float> {
 public:
  /// @brief Processes one block (audio thread, no allocation).
  void process(std::span<const float> in, std::span<float> out) override;
  /// @brief Applies the current gain to both copies, without ramps.
  void reset() override;

  /**
   * @brief Requests a new gain (GUI thread).
   * @param db  Gain in dB, clamped to [VOLUME_MIN_DB, VOLUME_MAX_DB].
   *            Non-finite values are ignored.
   */
  void set_gain_db(float db);

  /// @brief Enables or disables the volume stage with a ramp (GUI thread).
  void set_enabled(bool enabled) noexcept;
  /// @brief Whether the volume stage is enabled, as last requested.
  [[nodiscard]] bool is_enabled() const noexcept;

 protected:
  /// @brief Prepares both copies of the stage (outside the audio thread).
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  /// @brief Gain crossfade, in seconds.
  static constexpr double CHANGE_SECONDS = 0.010;
  /// @brief Ramp when enabling or disabling, in seconds.
  static constexpr double BYPASS_SECONDS = 0.020;

  /// @brief Writes the requested gain into one copy.
  void apply(volume<float>& stage) const;

  /// Copies and ramps; enabled from the start.
  crossfaded_stage<volume<float>> stage_{CHANGE_SECONDS, BYPASS_SECONDS, true};
  std::atomic<float> gain_db_{VOLUME_DEFAULT_DB};  ///< Requested gain in dB.
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_VOLUME_H
