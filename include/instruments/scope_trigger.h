/* Disparo del osciloscopio: aplica el disparo adaptativo al canal fuente y
 * guarda los instantes de disparo recientes para elegir con cuál armar
 * cada cuadro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Un cuadro disparado necesita las muestras posteriores al
 * disparo, que llegan después; por eso el osciloscopio recuerda los
 * eventos y elige uno cuyo cuadro ya se pueda completar (FR-8, M1-03).
 */

/**
 * @file scope_trigger.h
 * @brief Trigger events of the oscilloscope, kept until a frame uses them.
 */

#ifndef INSTRUMENTS_SCOPE_TRIGGER_H
#define INSTRUMENTS_SCOPE_TRIGGER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "dsp/adaptive_trigger.h"
#include "instruments/instrument_types.h"

namespace instruments {

/**
 * @class scope_trigger
 * @brief Finds the trigger events of the source channel and remembers the
 *        recent ones.
 *
 * @details
 * A frame triggered at instant p needs the samples up to its right edge,
 * which may lie seconds after p.  So the event found now is usually drawn
 * later, when those samples have arrived: render() asks for the newest
 * event whose frame can already be completed (latest_until()) or, in
 * single mode, for the first one after the arming instant (first_between()).
 *
 * Events are kept in a ring of positions (absolute sample index plus
 * fraction).  To cover the whole history with a fixed ring, an event is
 * stored only if it comes at least EVENT_SPACING_SECONDS after the last
 * stored one: a 10 kHz trigger fires every 0.1 ms, but frames are made at
 * most every few milliseconds, so storing every event would only fill the
 * ring with events that are never drawn.  Every stored position is still
 * a true crossing, so the frames keep the precision of the trigger.
 *
 * No allocation outside prepare(); not thread safe.
 */
class scope_trigger {
 public:
  /// Window over which the trigger measures the excursion (holds one
  /// period of 20 Hz, the slowest signal of NFR-8).
  static constexpr double WINDOW_SECONDS = 0.1;
  /// Minimum time between two stored events.
  static constexpr double EVENT_SPACING_SECONDS = 0.005;

  /**
   * @brief Sizes the detector and the ring, and forgets everything.
   * @param sample_rate      F_s, in Hz.
   * @param history_seconds  How far back events must be kept (the length
   *                         of the oscilloscope's history).
   * @warning Allocates: call it from prepare().
   */
  void prepare(double sample_rate, double history_seconds);

  /**
   * @brief Sets the trigger condition.
   *
   * A new level or slope keeps what was learned about the signal; a new
   * source channel is a different signal, so everything is forgotten.
   * @param condition  Source channel, level and slope.
   */
  void configure(const trigger_condition& condition) noexcept;

  /// @brief Forgets the signal and the stored events.
  void reset() noexcept;

  /**
   * @brief Discards the stored events and stores new ones only from
   *        @p position on (used to arm single mode).
   * @param position  Absolute position from which events count.
   */
  void arm_from(double position) noexcept;

  /// @brief Channel whose signal is watched.
  [[nodiscard]] channel source() const noexcept {
    return condition_.source;
  }

  /**
   * @brief Looks for events in the next block of the source channel.
   * @param samples      Block of the source channel, oldest first.
   * @param first_index  Absolute index of samples[0].
   */
  void process(std::span<const float> samples,
               std::int64_t first_index) noexcept;

  /**
   * @brief Newest stored event at or before @p limit.
   * @param limit  Latest position accepted.
   * @return Its position, or nothing if there is none.
   */
  [[nodiscard]] std::optional<double> latest_until(double limit) const noexcept;

  /**
   * @brief Oldest stored event in [from, limit].
   * @param from   Earliest position accepted.
   * @param limit  Latest position accepted.
   * @return Its position, or nothing if there is none.
   */
  [[nodiscard]] std::optional<double> first_between(
      double from, double limit) const noexcept;

  /// @brief The adaptive detector (for tests and diagnostics).
  [[nodiscard]] const dsp::adaptive_trigger& detector() const noexcept {
    return trigger_;
  }

 private:
  /// Adds an event to the ring if it respects the spacing.
  void store(double position) noexcept;

  /// Position of the k-th newest stored event (k = 0 is the newest).
  [[nodiscard]] double newest(std::size_t k) const noexcept;

  dsp::adaptive_trigger trigger_;
  trigger_condition condition_;
  /// Ring of stored event positions.
  std::vector<double> events_;
  /// Slot of the next stored event.
  std::size_t next_ = 0;
  /// Events stored, up to events_.size().
  std::size_t count_ = 0;
  /// Minimum distance between stored events, in samples.
  double spacing_ = 0.0;
  /// Events before this position are ignored (arm_from()).
  double armed_from_ = 0.0;
  /// Position of the last stored event, or no value.
  std::optional<double> last_stored_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SCOPE_TRIGGER_H
