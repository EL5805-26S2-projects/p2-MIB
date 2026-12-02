/* Autoescala del osciloscopio: a partir de la señal reciente propone la
 * escala y la posición vertical de cada canal visible, la escala
 * horizontal y el nivel de disparo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: FR-9 y NFR-8: pico a pico entre 30 % y 80 % de la altura,
 * entre 2 y 6 períodos en pantalla y nivel en el 50 % central, para 20 Hz
 * a 10 kHz y 0,01 a 1 FS (M1-06).
 */

/**
 * @file scope_autoscaler.h
 * @brief Proposes scales and trigger level for the recent signal.
 */

#ifndef INSTRUMENTS_SCOPE_AUTOSCALER_H
#define INSTRUMENTS_SCOPE_AUTOSCALER_H

#include <array>
#include <cstddef>
#include <optional>

#include "dsp/sample_history.h"
#include "instruments/oscilloscope.h"

namespace instruments {

/**
 * @struct signal_extent
 * @brief Excursion of a channel over the analysed window.
 */
struct signal_extent {
  float minimum = 0.0f;  ///< Smallest sample.
  float maximum = 0.0f;  ///< Largest sample.

  /// @brief maximum - minimum.
  [[nodiscard]] float peak_to_peak() const noexcept {
    return maximum - minimum;
  }
  /// @brief (maximum + minimum) / 2: the centre of the excursion.
  [[nodiscard]] float middle() const noexcept {
    return 0.5f * (maximum + minimum);
  }
};

/**
 * @class scope_autoscaler
 * @brief Measures the recent signal and proposes settings that fit it on
 *        screen.
 *
 * @details
 * Over the last WINDOW_SECONDS of signal (five periods of 20 Hz):
 *
 * 1. @b Vertical, per visible channel: with peak-to-peak V and the screen
 *    8 divisions high, the scale d must give V / (8 d) between 0.3 and 0.8.
 *    The proposal is the smallest 1-2-5 value d >= V / 6, so
 *    V / (8 d) <= 0.75.  Consecutive 1-2-5 values differ at most by a
 *    factor 2.5 and the value before d is below V / 6, so d < 2.5 V / 6 =
 *    V / 2.4 and V / (8 d) > 2.4 / 8 = 0.3.  The trace is centred: vertical_position = -middle / d
 *    divisions.  A channel without excursion keeps its scale.
 *
 * 2. @b Horizontal: the period T of the trigger's source channel is the
 *    median interval between its rising crossings of the middle level
 *    (with a hysteresis of 40 % of V, so a waveform that wiggles around the
 *    middle still counts one crossing per period).  The screen spans
 *    10 * s/div seconds, so 2 to 6 periods ask for s/div between 0.2 T and
 *    0.6 T; the proposal is the smallest 1-2-5 value >= 0.24 T, which lies
 *    in [0.24 T, 0.6 T) and gives 2.4 to 6 periods.  Without a period the
 *    horizontal scale is kept.
 *
 * 3. @b Trigger level: the middle of the source channel's excursion, the
 *    centre of the central half that NFR-8 asks for.  The screen is
 *    brought back to the trigger (horizontal_position = 0).
 *
 * All values are clamped to the ranges of FR-5.  The proposal is not
 * applied; mode, source, slope and the rest are kept.  Allocates a little
 * (the crossing intervals); it runs on demand, not per block.
 */
class scope_autoscaler {
 public:
  /// Signal analysed, in seconds back from the newest sample.
  static constexpr double WINDOW_SECONDS = 0.25;
  /// Target of V / (8 d) used to pick the vertical scale (upper bound).
  static constexpr double FILL_TARGET = 0.75;
  /// s/div is the smallest 1-2-5 value >= this fraction of the period.
  static constexpr double PERIOD_FRACTION = 0.24;
  /// Hysteresis of the period measurement, as a fraction of V.
  static constexpr double PERIOD_HYSTERESIS = 0.4;

  /**
   * @brief Proposes settings for the recent signal.
   * @param history      History of each channel, indexed by channel.
   * @param sample_rate  F_s, in Hz.
   * @param current      Current settings (the base of the proposal).
   * @return The proposal; @p current unchanged if there is no signal.
   */
  [[nodiscard]] scope_settings propose(
      const std::array<dsp::sample_history, CHANNEL_COUNT>& history,
      double sample_rate, const scope_settings& current) const;

  /**
   * @brief Minimum and maximum of the last @p window samples.
   * @param history  Samples of the channel.
   * @param window   Number of newest samples to look at.
   * @return The extent, or nothing if the history is empty.
   */
  [[nodiscard]] static std::optional<signal_extent> measure_extent(
      const dsp::sample_history& history, std::size_t window) noexcept;

  /**
   * @brief Period of the last @p window samples, in samples.
   * @param history  Samples of the channel.
   * @param window   Number of newest samples to look at.
   * @param extent   Excursion of those samples.
   * @return The median interval between rising crossings of the middle
   *         level, or nothing if fewer than two crossings were found.
   */
  [[nodiscard]] static std::optional<double> measure_period(
      const dsp::sample_history& history, std::size_t window,
      const signal_extent& extent);
};

}  // namespace instruments

#endif  // INSTRUMENTS_SCOPE_AUTOSCALER_H
