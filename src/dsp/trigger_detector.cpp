/* Detector de disparo: encuentra los cruces de una señal por un nivel con
 * la pendiente elegida, con histéresis contra el ruido e interpolación
 * lineal del instante del cruce entre dos muestras.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El osciloscopio sincroniza sus cuadros con el disparo (FR-8,
 * NFR-6, NFR-7, M1-02) y el analizador usa el mismo detector para referir
 * la fase al instante de disparo (M3-01).
 */

/**
 * @file trigger_detector.cpp
 * @brief Implementation of the trigger detector.
 *
 * @details
 * Only the non-template part lives here: configuration and the per-sample
 * state machine step().  process() is a template in the header so that
 * any callable (a lambda that stores the event, counts it, keeps only the
 * first one...) can receive the crossings without std::function and
 * without allocating.
 */

#include "dsp/trigger_detector.h"

#include <cmath>

namespace dsp {

/**
 * @brief Stores the trigger condition and restarts the detector.
 *
 * @details
 * Restarting is needed because the old state belongs to the old
 * condition: a detector armed for "rising through 0.5" must not report a
 * crossing of a new level just because it was armed before.
 *
 * Restriction: a negative or non-finite hysteresis would make the
 * re-arming threshold meaningless, so it is replaced by 0 (no
 * hysteresis: arm as soon as the signal is strictly on the other side of
 * the level).
 *
 * @param level       Level L to cross.
 * @param slope       Direction of the crossing.
 * @param hysteresis  Re-arming distance h.
 */
void trigger_detector::configure(float level, trigger_slope slope,
                                 float hysteresis) noexcept {
  level_ = level;
  slope_ = slope;
  hysteresis_ =
      (std::isfinite(hysteresis) && hysteresis > 0.0f) ? hysteresis : 0.0f;
  reset();
}

/**
 * @brief Disarms and forgets the last sample.
 *
 * @details
 * next_index_ is not touched: process() compares it with the index of the
 * next block to detect gaps, and a reset does not change where the stream
 * is.
 */
void trigger_detector::reset() noexcept {
  armed_ = false;
  has_previous_ = false;
  previous_ = 0.0f;
}

/**
 * @brief One step of the Schmitt-trigger state machine.
 *
 * @details
 * Input: the sample x with absolute index n; the state holds the previous
 * sample x0 = previous_ (index n - 1) when has_previous_ is true.
 *
 * For a rising slope (the falling one swaps "below" and "above"):
 *  1. Fire: if armed and x >= L, the signal went from below L (x0) to L or
 *     above (x).  The crossing lies between n - 1 and n.  Since the
 *     detector armed at a sample below L - h and has not fired since,
 *     every sample after the arming one is below L, so x0 < L and the
 *     denominator x - x0 is never 0.
 *  2. Arm: if x < L - h (strictly past the re-arming threshold).
 * A sample cannot do both: firing needs x >= L and arming x < L - h.
 *
 * Interpolation: between (n - 1, x0) and (n, x) the signal is taken as the
 * straight line x0 + (x - x0) * f, f in [0, 1].  Setting it equal to L:
 *
 *   x0 + (x - x0) * f = L   =>   f = (L - x0) / (x - x0)
 *
 * The same formula holds for both slopes: for a falling one, L - x0 and
 * x - x0 are both negative.  f is in (0, 1]: f = 1 means x lies exactly on
 * the level.  It is computed in double so that, with indices of millions
 * of samples, the position index + f keeps its sub-sample precision.
 *
 * Non-finite samples (NaN, inf) cannot be compared or interpolated, so
 * they break the stream like a gap: the detector restarts.
 *
 * @param x      The sample.
 * @param n      Its absolute index.
 * @param event  Receives the crossing when the function returns true.
 * @return True if a crossing ended at sample n.
 */
bool trigger_detector::step(float x, index_type n,
                            trigger_event& event) noexcept {
  if (!std::isfinite(x)) {
    reset();
    return false;
  }

  const bool rising = slope_ == trigger_slope::rising;
  // Sample at or past the level, in the direction of the slope.
  const bool reached = rising ? x >= level_ : x <= level_;
  // Sample strictly beyond the re-arming threshold L -/+ h.
  const bool rearm =
      rising ? x < level_ - hysteresis_ : x > level_ + hysteresis_;

  bool fired = false;
  if (armed_ && reached && has_previous_) {
    const double x0 = previous_;
    const double fraction =
        (static_cast<double>(level_) - x0) / (static_cast<double>(x) - x0);
    event.index = n - 1;  // the crossing starts at the previous sample
    event.fraction = fraction;
    armed_ = false;  // wait for the signal to go back past L -/+ h
    fired = true;
  } else if (rearm) {
    armed_ = true;
  }

  previous_ = x;
  has_previous_ = true;
  return fired;
}

}  // namespace dsp
