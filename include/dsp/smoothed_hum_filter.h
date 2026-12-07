/* Adaptador de filtro de red con crossfade al cambiar sus coeficientes.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: reconfigurar frecuencia y ancho sin reinicio audible del estado.
 *
 * Modificación: el doble estado, el crossfade y el bypass pasan a la
 * plantilla dsp::crossfaded_stage; se agregan comentarios Doxygen.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: quitar la duplicación entre los cuatro adaptadores suavizados
 * sin cambiar su interfaz ni su comportamiento.
 */

/**
 * @file smoothed_hum_filter.h
 * @brief Hum (mains) filter of route B that changes its notch frequency and
 *        bandwidth without clicks.
 */

#ifndef DSP_SMOOTHED_HUM_FILTER_H
#define DSP_SMOOTHED_HUM_FILTER_H

#include <atomic>

#include "core/audio_processor.h"
#include "dsp/crossfaded_stage.h"
#include "dsp/hum_filter.h"

namespace dsp {

/**
 * @class smoothed_hum_filter
 * @brief Route-B stage that wraps dsp::hum_filter in a crossfaded_stage.
 *
 * The GUI stores the requested frequency and bandwidth in atomics; the
 * audio thread writes them into the candidate copy and crossfades to it
 * in 20 ms.  Enabling or disabling ramps in 20 ms too.  Starts disabled.
 */
class smoothed_hum_filter final : public audio_processor<float> {
 public:
  /// @brief Processes one block (audio thread, no allocation).
  void process(std::span<const float> in, std::span<float> out) override;
  /// @brief Clears the filter state and applies the current parameters.
  void reset() override;

  /// @brief Enables or disables the filter with a ramp (GUI thread).
  void set_enabled(bool enabled) noexcept;
  /// @brief Whether the filter is enabled, as last requested.
  [[nodiscard]] bool is_enabled() const noexcept;

  /**
   * @brief Requests a new fundamental of the mains hum (GUI thread).
   * @param hz  Frequency in Hz; clamped to the range of dsp::hum_filter.
   *            Non-finite values are ignored.
   */
  void set_target_frequency(float hz);

  /**
   * @brief Requests a new notch bandwidth (GUI thread).
   * @param hz  Bandwidth in Hz; clamped to the range of dsp::hum_filter.
   *            Non-finite values are ignored.
   */
  void set_bandwidth_hz(float hz);

 protected:
  /// @brief Prepares both copies of the filter (outside the audio thread).
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  /// @brief Writes the requested parameters into one copy of the filter.
  void apply(hum_filter<float>& stage) const;

  crossfaded_stage<hum_filter<float>> stage_;            ///< Copies and ramps.
  std::atomic<float> frequency_{HUM_FILTER_DEFAULT_HZ};  ///< Requested f0.
  std::atomic<float> bandwidth_{
      HUM_FILTER_DEFAULT_BANDWIDTH_HZ};  ///< Requested bandwidth.
};

}  // namespace dsp

#endif  // DSP_SMOOTHED_HUM_FILTER_H
