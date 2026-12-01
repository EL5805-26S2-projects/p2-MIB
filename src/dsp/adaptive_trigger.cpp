/* Disparo adaptativo: el detector de disparo trabaja sobre la señal
 * suavizada con un promedio móvil ajustado al período, con el umbral de
 * rearme a medio camino entre el nivel y el extremo reciente de la señal.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Cumplir NFR-7 (SNR 20 dB, nivel en el 50 % central) con
 * cualquier amplitud, frecuencia y Fs sin que el usuario ajuste nada, y
 * sin degradar la precisión de NFR-6 (M1-02).
 *
 * Modificación: no informa cruces hasta medir una ventana completa.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Al arrancar, sin excursión medida, la histéresis es nula y
 * el ruido producía disparos falsos en los primeros cuadros; las pruebas
 * de aceptación lo detectaron (NFR-7, M1-09).
 */

/**
 * @file adaptive_trigger.cpp
 * @brief Implementation of the adaptive trigger.
 */

#include "dsp/adaptive_trigger.h"

#include <algorithm>
#include <cmath>

namespace dsp {

/**
 * @brief Sizes the extreme window and the longest smoothing, and forgets
 *        the signal.
 *
 * @details
 * The slowest signal that fits in the window has a period of about
 * window_samples, so the longest smoothing ever needed is
 * window_samples / PERIOD_FRACTION (120 samples for 0.1 s at 48 kHz).
 *
 * @param window_samples  Window over which the extremes are measured.
 */
void adaptive_trigger::prepare(std::size_t window_samples) {
  warm_up_ = window_samples;
  excursion_.reserve(window_samples);
  smoother_.reserve(static_cast<std::size_t>(
      static_cast<double>(window_samples) / PERIOD_FRACTION));
  reset();
}

/**
 * @brief Stores the condition and the hysteresis rule.
 *
 * @details
 * The detector gets the new level and slope and restarts; its hysteresis
 * is set right away from the excursion already measured, so a change of
 * level does not wait for a new segment to tolerate noise.  The smoothing
 * and the period estimate describe the signal, so they are kept.
 *
 * @param level               Level L.
 * @param slope               Direction of the crossing.
 * @param ratio               h as a fraction of the distance to the
 *                            arming extreme.
 * @param minimum_hysteresis  Lower bound of h.
 */
void adaptive_trigger::configure(float level, trigger_slope slope, float ratio,
                                 float minimum_hysteresis) noexcept {
  ratio_ = (std::isfinite(ratio) && ratio > 0.0f) ? ratio : 0.0f;
  minimum_hysteresis_ =
      (std::isfinite(minimum_hysteresis) && minimum_hysteresis > 0.0f)
          ? minimum_hysteresis
          : 0.0f;
  detector_.configure(level, slope, 0.0f);
  update_hysteresis();
}

/**
 * @brief Forgets everything learned about the signal.
 *
 * @details
 * Used when the signal itself starts over (prepare, restart after a
 * stop): its extremes and period no longer apply, so the smoothing goes
 * back to M = 1 until new crossings measure the period again.
 */
void adaptive_trigger::reset() noexcept {
  excursion_.clear();
  smoother_.set_length(1);
  detector_.reset();
  interval_count_ = 0;
  interval_next_ = 0;
  has_last_crossing_ = false;
  measured_ = 0;
  update_hysteresis();
}

/**
 * @brief Restarts the parts that need consecutive samples.
 *
 * @details
 * After a gap the smoothing window would mix samples from both sides of
 * it, and the detector would interpolate across it; both restart.  The
 * interval to the next crossing would include the gap, so it is not used
 * for the period.  The extremes and the period stay valid.
 */
void adaptive_trigger::restart_stream() noexcept {
  smoother_.reset();
  detector_.reset();
  has_last_crossing_ = false;
}

/**
 * @brief One sample through the chain smoothing -> extremes -> detector.
 *
 * @details
 * 1. Gaps and non-finite samples restart the stream.  Finite samples count
 *    towards the warm-up window.
 * 2. The moving average produces y[n], the mean of x[n-M+1] .. x[n]; while
 *    its window fills, there is no y and nothing else happens.
 * 3. The tracker sees y first; when it closes a segment, h is updated
 *    before the detector uses the same sample (fixed sample counts, so
 *    the result does not depend on the block size).
 * 4. The detector looks for the crossing on y, with y[n] at index n.
 * 5. During the warm-up window a crossing is not reported (the detector
 *    still runs, so its armed state is ready when the window ends).
 * 6. A crossing found at position p on y happened on x at
 *    p - (M - 1) / 2, because y[n] is centred on n - (M - 1) / 2.
 *    The position is split again into index + fraction with the fraction
 *    in (0, 1], the convention of trigger_event.
 *
 * @param x      The sample.
 * @param n      Its absolute index.
 * @param event  Receives the crossing when the function returns true.
 * @return True if a crossing was found.
 */
bool adaptive_trigger::process_sample(float x, trigger_detector::index_type n,
                                      trigger_event& event) noexcept {
  if (n != next_index_) {
    restart_stream();
  }
  next_index_ = n + 1;
  if (!std::isfinite(x)) {
    restart_stream();
    return false;
  }

  if (measured_ < warm_up_) {
    ++measured_;
  }
  if (!smoother_.push(x)) {
    return false;  // smoothing window not full yet
  }
  const float y = smoother_.value();
  if (excursion_.push(y)) {
    update_hysteresis();
  }

  trigger_event on_y;
  if (!detector_.process_sample(y, n, on_y) || !warmed_up()) {
    return false;
  }
  // Undo the delay of the moving average.
  const double position = on_y.position() - smoother_.delay();
  // index = ceil(position) - 1 keeps the fraction in (0, 1].
  event.index =
      static_cast<trigger_detector::index_type>(std::ceil(position)) - 1;
  event.fraction = position - static_cast<double>(event.index);
  note_crossing(position);
  return true;
}

/**
 * @brief Updates the period estimate and, if needed, the smoothing.
 *
 * @details
 * The interval between two consecutive crossings is one period, unless one
 * of them was false.  The median of the last PERIOD_HISTORY intervals
 * ignores a minority of wrong ones (a mean would not).  With at least 3
 * intervals, the target length is M = round(T / PERIOD_FRACTION), at
 * least 1 and at most the size reserved.  It is applied only when it
 * differs from the current one by LENGTH_CHANGE_RATIO or more, because
 * set_length() restarts the filter (M samples without detection) and
 * the detector (one period may be missed).
 *
 * @param position  Position of the crossing, in samples of x.
 */
void adaptive_trigger::note_crossing(double position) noexcept {
  if (has_last_crossing_) {
    intervals_[interval_next_] = position - last_crossing_;
    interval_next_ = (interval_next_ + 1) % PERIOD_HISTORY;
    interval_count_ = std::min(interval_count_ + 1, PERIOD_HISTORY);
  }
  last_crossing_ = position;
  has_last_crossing_ = true;
  if (interval_count_ < 3) {
    return;
  }

  // Median of the stored intervals.
  std::array<double, PERIOD_HISTORY> sorted = intervals_;
  const auto end =
      sorted.begin() + static_cast<std::ptrdiff_t>(interval_count_);
  const auto middle =
      sorted.begin() + static_cast<std::ptrdiff_t>(interval_count_ / 2);
  std::nth_element(sorted.begin(), middle, end);
  const double period = *middle;

  const auto target = static_cast<std::size_t>(
      std::clamp(std::round(period / PERIOD_FRACTION), 1.0,
                 static_cast<double>(smoother_.max_length())));
  const auto current = static_cast<double>(smoother_.length());
  const auto wanted = static_cast<double>(target);
  if (wanted >= current * LENGTH_CHANGE_RATIO ||
      wanted * LENGTH_CHANGE_RATIO <= current) {
    smoother_.set_length(target);
    detector_.reset();
  }
}

/**
 * @brief h = max(ratio * distance from the level to the arming extreme,
 *         minimum hysteresis).
 *
 * @details
 * The detector re-arms on the side opposite to the slope: below L for a
 * rising slope, above L for a falling one.  The distance d from L to the
 * recent extreme on that side is how far the signal goes past the level:
 *
 *   rising:  d = L - min        falling:  d = max - L
 *
 * With h = ratio * d (0.5 by default) the re-arming threshold L -/+ h sits
 * halfway between the level and that extreme: always reachable by the
 * signal, and as far from the level as possible on that side.  If the
 * level lies beyond the extreme, d is negative (the signal never crosses
 * it) and h falls back to the minimum, as it does with an empty window.
 * set_hysteresis() keeps the armed state, so a crossing in progress is
 * not lost.
 */
void adaptive_trigger::update_hysteresis() noexcept {
  float h = 0.0f;
  if (!excursion_.empty()) {
    const float level = detector_.level();
    const float distance = detector_.slope() == trigger_slope::rising
                               ? level - excursion_.minimum()
                               : excursion_.maximum() - level;
    h = ratio_ * distance;
  }
  detector_.set_hysteresis(std::max(h, minimum_hysteresis_));
}

}  // namespace dsp
