/* Detector de disparo: encuentra los cruces de una señal por un nivel con
 * la pendiente elegida, con histéresis contra el ruido e interpolación
 * lineal del instante del cruce entre dos muestras.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El osciloscopio sincroniza sus cuadros con el disparo (FR-8,
 * NFR-6, NFR-7, M1-02) y el analizador usa el mismo detector para referir
 * la fase al instante de disparo (M3-01).
 *
 * Modificación: muestra por muestra pública y cambio de histéresis sin
 * reiniciar el estado.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que dsp::adaptive_trigger ajuste la histéresis a la
 * excursión de la señal mientras la procesa (NFR-7).
 */

/**
 * @file trigger_detector.h
 * @brief Level-crossing detector with hysteresis and sub-sample timing.
 */

#ifndef DSP_TRIGGER_DETECTOR_H
#define DSP_TRIGGER_DETECTOR_H

#include <cstddef>
#include <cstdint>
#include <span>

namespace dsp {

/// @brief Direction in which the signal must cross the trigger level.
enum class trigger_slope : std::uint8_t {
  rising,  ///< From below the level to the level or above.
  falling  ///< From above the level to the level or below.
};

/**
 * @struct trigger_event
 * @brief One crossing of the trigger level.
 *
 * The crossing happened between the samples with absolute index
 * @c index and @c index + 1, at the fraction @c fraction of the way:
 * its position is index + fraction samples, so its time is
 * (index + fraction) / F_s.
 */
struct trigger_event {
  std::int64_t index = 0;  ///< Absolute index of the sample before it.
  double fraction = 0.0;   ///< Where between the two samples, in (0, 1].

  /// @brief Position of the crossing, in samples (absolute index units).
  [[nodiscard]] double position() const noexcept {
    return static_cast<double>(index) + fraction;
  }
};

/**
 * @class trigger_detector
 * @brief Finds, sample by sample, where a signal crosses a level in a
 *        given direction, ignoring the wiggles that noise adds near it.
 *
 * @details
 * The detector is a two-state machine (Schmitt trigger).  For a rising
 * slope with level L and hysteresis h:
 *  - @b disarmed: waits until the signal goes below L - h, then arms;
 *  - @b armed: waits until the signal reaches L; that is a crossing.
 *    It reports it and disarms.
 * So after one crossing, the signal must go back below L - h before the
 * next one counts: noise of peak amplitude below h around L can no
 * longer fire the trigger several times on the same edge (NFR-7).  The
 * falling slope is the mirror image: arm above L + h, fire at or below L.
 *
 * The instant of the crossing is found by linear interpolation between
 * the last sample before the level (x0) and the first one at or past it
 * (x1):
 *
 *   fraction = (L - x0) / (x1 - x0)
 *
 * which gives a time finer than one sampling period (NFR-6).
 *
 * The detector works on a stream: blocks are given to process() one after
 * the other with their absolute index, and a crossing that falls between
 * the last sample of a block and the first of the next one is still found,
 * because the detector remembers the last sample.  It does not allocate,
 * lock or throw.
 *
 * Not thread safe: one thread at a time, like the instruments that own it.
 */
class trigger_detector {
 public:
  /// Absolute index of a sample (same convention as dsp::sample_history).
  using index_type = std::int64_t;

  /**
   * @brief Sets the condition and forgets the state, like reset().
   * @param level       Level L to cross, in the units of the signal (FS).
   * @param slope       Direction of the crossing.
   * @param hysteresis  Distance h beyond the level that re-arms the
   *                    detector; negative or non-finite values become 0.
   */
  void configure(float level, trigger_slope slope, float hysteresis) noexcept;

  /**
   * @brief Forgets the last sample and disarms.
   *
   * The next sample given to process() cannot complete a crossing, since
   * there is no sample before it to interpolate from.
   */
  void reset() noexcept;

  /**
   * @brief Changes the hysteresis without touching the state.
   *
   * Unlike configure(), the detector stays armed or disarmed as it was, so
   * the hysteresis can follow the signal while it is being processed
   * (see dsp::adaptive_trigger).
   * @param hysteresis  New re-arming distance h; negative or non-finite
   *                    values become 0.
   */
  void set_hysteresis(float hysteresis) noexcept;

  /**
   * @brief Feeds one sample to the detector.
   *
   * @param x      The sample.
   * @param n      Its absolute index.  If it does not follow the last
   *               sample processed, the detector treats it as a gap and
   *               starts over (reset()) before using @p x.
   * @param event  Receives the crossing when the function returns true.
   * @return True if a crossing ended at sample @p n.
   */
  bool process_sample(float x, index_type n, trigger_event& event) noexcept;

  /**
   * @brief Looks for crossings in a block of consecutive samples.
   *
   * @param samples      The block, oldest first.
   * @param first_index  Absolute index of samples[0].  If it does not
   *                     follow the last sample processed, the detector
   *                     treats it as a gap and starts over (reset()).
   * @param on_event     Called as on_event(trigger_event) for every
   *                     crossing, in time order.  It must not throw.
   */
  template <typename EventHandler>
  void process(std::span<const float> samples, index_type first_index,
               EventHandler&& on_event) noexcept {
    trigger_event event;
    for (std::size_t i = 0; i < samples.size(); ++i) {
      const index_type n = first_index + static_cast<index_type>(i);
      if (process_sample(samples[i], n, event)) {
        on_event(event);
      }
    }
  }

  /// @brief Level L being watched.
  [[nodiscard]] float level() const noexcept {
    return level_;
  }

  /// @brief Direction of the crossing being watched.
  [[nodiscard]] trigger_slope slope() const noexcept {
    return slope_;
  }

  /// @brief Hysteresis h, always finite and non-negative.
  [[nodiscard]] float hysteresis() const noexcept {
    return hysteresis_;
  }

  /// @brief Whether the signal already went past the re-arming threshold,
  ///        so that the next crossing of the level will be reported.
  [[nodiscard]] bool armed() const noexcept {
    return armed_;
  }

 private:
  float level_ = 0.0f;
  trigger_slope slope_ = trigger_slope::rising;
  float hysteresis_ = 0.0f;
  /// True after the signal went past the re-arming threshold.
  bool armed_ = false;
  /// Whether previous_ holds a valid sample to interpolate from.
  bool has_previous_ = false;
  /// Last sample processed.
  float previous_ = 0.0f;
  /// Index the next sample must have to continue the stream.
  index_type next_index_ = 0;
};

}  // namespace dsp

#endif  // DSP_TRIGGER_DETECTOR_H
