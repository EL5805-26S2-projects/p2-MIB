/* Adaptador de línea de retardo con doble estado y crossfade.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: suavizar cambios de modo, retardo, alpha y bypass en la ruta B.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage, que también reemplaza la rampa propia de
 * habilitación (20 ms, igual que antes); se agregan comentarios Doxygen.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_delay.h
 * @brief Echo/rebound delay line of route B that changes its parameters
 *        without clicks.
 */

#ifndef DSP_SMOOTHED_DELAY_H
#define DSP_SMOOTHED_DELAY_H

#include <atomic>

#include "core/audio_processor.h"
#include "dsp/crossfaded_stage.h"
#include "dsp/delay_line.h"

namespace dsp {

/**
 * @class smoothed_delay
 * @brief Route-B stage that wraps dsp::delay_line in a crossfaded_stage.
 *
 * A change of delay, alpha or mode crossfades in 20 ms to the candidate
 * copy, which has been filling its delay buffer with the same input all
 * along.  Enabling or disabling ramps in 20 ms.  Starts disabled, in
 * rebound mode with 250 ms and alpha 0.5.
 */
class smoothed_delay final : public audio_processor<float> {
 public:
  /// @brief Processes one block (audio thread, no allocation).
  void process(std::span<const float> in, std::span<float> out) override;
  /// @brief Clears both delay buffers and applies the current parameters.
  void reset() override;

  /**
   * @brief Requests a new delay (GUI thread).
   * @param delay_ms  Delay in ms, clamped to [DELAY_MIN_MS, DELAY_MAX_MS].
   *                  Non-finite values are ignored.
   */
  void set_delay_ms(float delay_ms);

  /**
   * @brief Requests a new feedback/feedforward coefficient (GUI thread).
   * @param alpha  Clamped to [DELAY_ALPHA_MIN, DELAY_ALPHA_MAX].
   *               Non-finite values are ignored.
   */
  void set_alpha(float alpha);

  /// @brief Requests echo or rebound mode (GUI thread).
  void set_mode(delay_mode mode) noexcept;
  /// @brief Enables or disables the delay with a ramp (GUI thread).
  void set_enabled(bool enabled) noexcept;
  /// @brief Whether the delay is enabled, as last requested.
  [[nodiscard]] bool is_enabled() const noexcept;

 protected:
  /// @brief Prepares both delay lines (outside the audio thread).
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  /// @brief Writes the requested delay, alpha and mode into one copy.
  void apply(delay_line<float>& stage) const;

  crossfaded_stage<delay_line<float>> stage_;  ///< Copies and ramps.
  std::atomic<float> delay_ms_{250.0F};        ///< Requested delay in ms.
  std::atomic<float> alpha_{0.5F};             ///< Requested coefficient.
  std::atomic<delay_mode> mode_{delay_mode::rebound};  ///< Requested mode.
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_DELAY_H
