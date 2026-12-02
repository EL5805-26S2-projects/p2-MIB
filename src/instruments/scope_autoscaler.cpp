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
 * @file scope_autoscaler.cpp
 * @brief Implementation of the autoscale.
 */

#include "instruments/scope_autoscaler.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "dsp/bin_extrema.h"
#include "dsp/trigger_detector.h"
#include "instruments/scope_scales.h"

namespace instruments {

namespace {

/// Peak-to-peak below which a channel counts as silent (FS).
constexpr float SILENT_PEAK_TO_PEAK = 1e-6f;

/// First absolute index of the last @p window samples of @p history.
std::int64_t window_start(const dsp::sample_history& history,
                          std::size_t window) noexcept {
  const std::int64_t wanted =
      history.end_index() - static_cast<std::int64_t>(window);
  return std::max(wanted, history.begin_index());
}

}  // namespace

/**
 * @brief Minimum and maximum of the recent samples.
 *
 * @details
 * A single bin of dsp::bin_extrema covering the window gives both
 * extremes in one pass, reusing the same code as the trace.
 *
 * @param history  Samples of the channel.
 * @param window   Number of newest samples.
 * @return The extent, or nothing if the window holds no sample.
 */
std::optional<signal_extent> scope_autoscaler::measure_extent(
    const dsp::sample_history& history, std::size_t window) noexcept {
  const std::int64_t first = window_start(history, window);
  const auto count = static_cast<double>(history.end_index() - first);
  if (count <= 0.0) {
    return std::nullopt;
  }
  dsp::bin_extremum bin;
  dsp::bin_extrema(history, static_cast<double>(first), count,
                   std::span<dsp::bin_extremum>(&bin, 1));
  if (bin.empty()) {
    return std::nullopt;
  }
  return signal_extent{bin.minimum, bin.maximum};
}

/**
 * @brief Period from the rising crossings of the middle level.
 *
 * @details
 * A dsp::trigger_detector watches the window with level = middle and
 * hysteresis = 40 % of the peak-to-peak, so it re-arms only near the
 * minimum: one crossing per period even for waveforms with several
 * wiggles around the middle.  The intervals between consecutive crossings
 * are periods; their median is robust to a stray one (a mean is not).
 *
 * @param history  Samples of the channel.
 * @param window   Number of newest samples.
 * @param extent   Excursion of the window.
 * @return The period in samples, or nothing with fewer than two crossings.
 */
std::optional<double> scope_autoscaler::measure_period(
    const dsp::sample_history& history, std::size_t window,
    const signal_extent& extent) {
  dsp::trigger_detector detector;
  detector.configure(
      extent.middle(), dsp::trigger_slope::rising,
      static_cast<float>(PERIOD_HYSTERESIS) * extent.peak_to_peak());

  std::vector<double> crossings;
  for (std::int64_t n = window_start(history, window); n < history.end_index();
       ++n) {
    dsp::trigger_event event;
    if (detector.process_sample(history.at(n), n, event)) {
      crossings.push_back(event.position());
    }
  }
  if (crossings.size() < 2) {
    return std::nullopt;
  }
  // Intervals between consecutive crossings, and their median.
  std::vector<double> intervals(crossings.size() - 1);
  for (std::size_t k = 1; k < crossings.size(); ++k) {
    intervals[k - 1] = crossings[k] - crossings[k - 1];
  }
  const auto middle =
      intervals.begin() + static_cast<std::ptrdiff_t>(intervals.size() / 2);
  std::nth_element(intervals.begin(), middle, intervals.end());
  return *middle;
}

/**
 * @brief Builds the proposal described in the class documentation.
 *
 * @details
 * The steps, with V the peak-to-peak and T the period:
 *  - vertical: d = smallest 1-2-5 value >= V / (8 * 0.75) = V / 6, within
 *    1 mFS/div .. 1 FS/div; position = -middle / d, which moves the
 *    centre of the excursion to the centre of the screen (a value v is
 *    drawn v / d + position divisions above the centre);
 *  - horizontal: s/div = smallest 1-2-5 value >= 0.24 T (T in seconds =
 *    samples / F_s), within 10 us/div .. 1 s/div;
 *  - trigger: level = middle of the source channel; horizontal_position
 *    back to 0.
 * A channel that is not visible keeps its settings, except when it is the
 * trigger source, whose level and period are still measured.
 *
 * @param history      Histories of A and B.
 * @param sample_rate  F_s, in Hz.
 * @param current      Current settings.
 * @return The proposal.
 */
scope_settings scope_autoscaler::propose(
    const std::array<dsp::sample_history, CHANNEL_COUNT>& history,
    double sample_rate, const scope_settings& current) const {
  scope_settings proposal = current;
  if (!(sample_rate > 0.0)) {
    return proposal;
  }
  const auto window =
      static_cast<std::size_t>(std::ceil(WINDOW_SECONDS * sample_rate));

  // 1. Vertical scale and position of each visible channel.
  for (std::size_t c = 0; c < CHANNEL_COUNT; ++c) {
    if (!current.visible[c]) {
      continue;
    }
    const auto extent = measure_extent(history[c], window);
    if (!extent || extent->peak_to_peak() < SILENT_PEAK_TO_PEAK) {
      continue;  // silent channel: keep its scale
    }
    const auto& scales = vertical_scales();
    const double scale = scales.at(scales.index_at_least(
        extent->peak_to_peak() / (VERTICAL_DIVISIONS * FILL_TARGET)));
    proposal.fs_per_division[c] = scale;
    proposal.vertical_position[c] = -extent->middle() / scale;
  }

  // 2 and 3. Period and level of the trigger's source channel.
  const auto& source = history[index(current.trigger.source)];
  const auto extent = measure_extent(source, window);
  if (!extent || extent->peak_to_peak() < SILENT_PEAK_TO_PEAK) {
    return proposal;
  }
  proposal.trigger.level = extent->middle();
  proposal.horizontal_position = 0.0;
  const auto period = measure_period(source, window, *extent);
  if (period) {
    const double seconds = *period / sample_rate;
    const auto& scales = time_scales();
    proposal.seconds_per_division =
        scales.at(scales.index_at_least(PERIOD_FRACTION * seconds));
  }
  return proposal;
}

}  // namespace instruments
