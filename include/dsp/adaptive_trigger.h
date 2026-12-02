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
 * @file adaptive_trigger.h
 * @brief Trigger that adapts its noise rejection to the signal.
 */

#ifndef DSP_ADAPTIVE_TRIGGER_H
#define DSP_ADAPTIVE_TRIGGER_H

#include <array>
#include <cstddef>
#include <span>

#include "dsp/excursion_tracker.h"
#include "dsp/moving_average.h"
#include "dsp/trigger_detector.h"

namespace dsp {

/**
 * @class adaptive_trigger
 * @brief A dsp::trigger_detector fed with a smoothed copy of the signal,
 *        with a hysteresis and a smoothing that follow the signal.
 *
 * @details
 * Per sample x[n] the chain is:
 *
 * @verbatim
 *   x[n] -> moving_average (M) -> y[n] -> excursion_tracker -> h
 *                                     \-> trigger_detector (L, slope, h)
 *                                           -> crossing on y
 *                                           -> minus (M - 1)/2 -> event
 * @endverbatim
 *
 * @par 1. Hysteresis halfway to the arming extreme
 * h = max(ratio * d, minimum hysteresis), with d the distance from the
 * level to the recent extreme of y on the side where the detector re-arms:
 * d = L - minimum for a rising slope, d = maximum - L for a falling one.
 * With ratio 0.5 the re-arming threshold L -/+ h sits halfway between the
 * level and that extreme, so it is always inside the excursion (the signal
 * re-arms the detector once per period for any level and amplitude).
 *
 * @par 2. Smoothing proportional to the period
 * At SNR 20 dB the noise has sigma = 0.071 A.  With the level at the edge
 * of the central half of the excursion (L = +-0.5 A, allowed by NFR-7),
 * the threshold is only 0.25 A (3.5 sigma) from the level, and a slow sine
 * sampled fast spends thousands of samples near it per period: some noisy
 * sample eventually re-arms or fires the detector at the wrong time.
 * The number of chances grows with the samples per period T, so the
 * smoothing grows with it too: M = round(T / PERIOD_FRACTION), which
 * divides sigma by sqrt(M) (by 7 for 50 Hz at 96 kHz).  For a sine,
 * M = T / 40 keeps the gain at 0.999, so the level of the crossing barely
 * moves, and the moving average delays every frequency by exactly
 * (M - 1) / 2 samples, which is subtracted from the crossing: the instant
 * is not biased.  Fast signals (T < 60) get M = 1, i.e. no smoothing, so
 * the precision of NFR-6 (1 to 10 kHz, SNR 60 dB) is untouched.
 *
 * T is the median of the last PERIOD_HISTORY intervals between crossings,
 * robust to an occasional false crossing.  M only changes when the target
 * differs by a factor LENGTH_CHANGE_RATIO, to avoid restarting the filter
 * for small changes; a restart costs M samples during which nothing is
 * detected.
 *
 * @par 3. Warm-up
 * Until one whole window has been measured (prepare()'s window_samples
 * since the last reset), the hysteresis does not yet describe the signal:
 * at the very start it is 0 and noise fires the detector at random.  So
 * crossings are not reported during that first window; the detector,
 * the extremes and the smoothing keep working, so the first crossing
 * after it is already reliable.  It costs one window (0.1 s for the
 * oscilloscope) after a prepare, a restart or a change of source.
 *
 * Everything changes at fixed sample counts, so the crossings found do not
 * depend on how the signal is split into blocks.  No allocation outside
 * prepare(); not thread safe.
 */
class adaptive_trigger {
 public:
  /// Default hysteresis, as a fraction of the distance from the level to
  /// the recent extreme on the arming side (halfway).
  static constexpr float DEFAULT_RATIO = 0.5f;
  /// The smoothing length is the estimated period divided by this.
  static constexpr double PERIOD_FRACTION = 40.0;
  /// Intervals between crossings used to estimate the period.
  static constexpr std::size_t PERIOD_HISTORY = 5;
  /// Factor by which the target length must differ to change it.
  static constexpr double LENGTH_CHANGE_RATIO = 1.5;

  /**
   * @brief Sizes the measurement window and the smoothing, and forgets the
   *        signal.
   * @param window_samples  Window over which the extremes are measured, in
   *                        samples; it should hold at least one period of
   *                        the slowest signal (e.g. 0.1 s for 20 Hz).  The
   *                        longest smoothing is window_samples /
   *                        PERIOD_FRACTION.
   * @warning Allocates: call it from prepare().
   */
  void prepare(std::size_t window_samples);

  /**
   * @brief Sets the trigger condition.
   *
   * The detector restarts (it must not fire for an old condition), but
   * what was learned about the signal (extremes, period, smoothing) is
   * kept, since it does not depend on the condition.
   *
   * @param level               Level L to cross, in FS.
   * @param slope               Direction of the crossing.
   * @param ratio               Hysteresis as a fraction of the distance
   *                            from the level to the arming extreme
   *                            (negative becomes 0).
   * @param minimum_hysteresis  Lower bound of h, in FS (negative becomes
   *                            0).
   */
  void configure(float level, trigger_slope slope, float ratio = DEFAULT_RATIO,
                 float minimum_hysteresis = 0.0f) noexcept;

  /// @brief Forgets the signal: detector, extremes, period and smoothing.
  void reset() noexcept;

  /**
   * @brief Feeds one sample.
   * @param x      The sample.
   * @param n      Its absolute index; a gap or a non-finite sample
   *               restarts the smoothing and the detector.
   * @param event  Receives the crossing, in the time of @p x, when the
   *               function returns true.
   * @return True if a crossing was found at this sample.
   */
  bool process_sample(float x, trigger_detector::index_type n,
                      trigger_event& event) noexcept;

  /**
   * @brief Looks for crossings in a block of consecutive samples.
   * @param samples      The block, oldest first.
   * @param first_index  Absolute index of samples[0].
   * @param on_event     Called as on_event(trigger_event) for every
   *                     crossing, in time order.  It must not throw.
   */
  template <typename EventHandler>
  void process(std::span<const float> samples,
               trigger_detector::index_type first_index,
               EventHandler&& on_event) noexcept {
    trigger_event event;
    for (std::size_t i = 0; i < samples.size(); ++i) {
      const auto n = first_index + static_cast<trigger_detector::index_type>(i);
      if (process_sample(samples[i], n, event)) {
        on_event(event);
      }
    }
  }

  /// @brief Hysteresis in use now, in FS.
  [[nodiscard]] float hysteresis() const noexcept {
    return detector_.hysteresis();
  }

  /// @brief Whether a whole window has been measured, so crossings are
  ///        reported.
  [[nodiscard]] bool warmed_up() const noexcept {
    return measured_ >= warm_up_;
  }

  /// @brief Length M of the smoothing in use now (1: none).
  [[nodiscard]] std::size_t smoothing() const noexcept {
    return smoother_.length();
  }

  /// @brief The underlying detector (level, slope, armed state).
  [[nodiscard]] const trigger_detector& detector() const noexcept {
    return detector_;
  }

  /// @brief The excursion measured on the smoothed signal.
  [[nodiscard]] const excursion_tracker& excursion() const noexcept {
    return excursion_;
  }

 private:
  /// Sets the detector's hysteresis from the current excursion.
  void update_hysteresis() noexcept;

  /// Restarts the smoothing and the detector after a gap in the stream.
  void restart_stream() noexcept;

  /**
   * Records a crossing at @p position (samples of x) for the period
   * estimate, and changes the smoothing length if the period asks for it.
   */
  void note_crossing(double position) noexcept;

  trigger_detector detector_;
  excursion_tracker excursion_;
  moving_average smoother_;
  /// Hysteresis as a fraction of the distance to the arming extreme.
  float ratio_ = DEFAULT_RATIO;
  /// Lower bound of the hysteresis, in FS.
  float minimum_hysteresis_ = 0.0f;
  /// Index the next sample must have to continue the stream.
  trigger_detector::index_type next_index_ = 0;
  /// Last intervals between crossings, in samples (ring).
  std::array<double, PERIOD_HISTORY> intervals_{};
  /// Intervals stored, up to PERIOD_HISTORY.
  std::size_t interval_count_ = 0;
  /// Ring slot for the next interval.
  std::size_t interval_next_ = 0;
  /// Position of the last crossing, valid if has_last_crossing_.
  double last_crossing_ = 0.0;
  bool has_last_crossing_ = false;
  /// Samples measured since the last reset (counts up to the window).
  std::size_t measured_ = 0;
  /// Samples to measure before crossings are reported (the window).
  std::size_t warm_up_ = 0;
};

}  // namespace dsp

#endif  // DSP_ADAPTIVE_TRIGGER_H
