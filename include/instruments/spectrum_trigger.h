/* Adaptador del detector de disparo del osciloscopio para el analizador de
 * espectro: escucha el canal fuente y guarda los instantes de cruce con su
 * índice absoluto, sin modificar dsp::trigger_detector.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): reutilizar el detector del osciloscopio para que
 * la compuerta de cuadros del analizador empiece después de un cruce real.
 */

/**
 * @file spectrum_trigger.h
 * @brief Trigger events of the spectrum analyzer, with absolute positions.
 */

#ifndef INSTRUMENTS_SPECTRUM_TRIGGER_H
#define INSTRUMENTS_SPECTRUM_TRIGGER_H

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "dsp/trigger_detector.h"
#include "instruments/instrument_types.h"

namespace instruments {

/**
 * @class spectrum_trigger
 * @brief Feeds the oscilloscope's trigger detector with one channel and
 *        keeps the recent crossings.
 *
 * @details
 * dsp::trigger_detector is used as is: the same level-crossing detector,
 * hysteresis and sub-sample interpolation as the oscilloscope (M1-02).
 * This adapter only maps instruments::trigger_condition to its arguments,
 * chooses the source channel and stores the crossing positions in a ring,
 * so the frame gate can consume them in time order.
 *
 * A position p is an absolute sample position: the crossing lies between
 * samples floor(p) and floor(p) + 1.  The first sample after it is
 * floor(p) + 1.
 *
 * prepare() is the only call that allocates.  configure(), arm_from(),
 * process(), pop() and clear() do not allocate, lock or throw, so they can
 * run on every block of the instrument thread (NFR-1).
 */
class spectrum_trigger {
 public:
  /// Absolute sample index, as in dsp::trigger_detector.
  using index_type = dsp::trigger_detector::index_type;

  /// @brief Allocates the ring for at most @p max_events events.
  /// @warning Allocates: call it from prepare(), never per block.
  void prepare(std::size_t max_events);

  /**
   * @brief Sets the condition and, when it changes, forgets the signal.
   *
   * A new source, level or slope restarts the detector and discards the
   * stored events; only crossings at or after @p arm_from are stored.
   * Repeating the same condition keeps the stream and its events.
   *
   * @param condition  Source channel, level and slope.
   * @param arm_from   First absolute position that counts.
   */
  void configure(const trigger_condition& condition, index_type arm_from);

  /// @brief Forgets the signal and its events, and arms from @p arm_from.
  void reset(index_type arm_from);

  /**
   * @brief Discards the events and ignores those before @p arm_from.
   *
   * Unlike reset(), the detector keeps its armed state, so a crossing in
   * progress is not lost.
   */
  void arm_from(index_type arm_from);

  /// @brief Looks for events in the next block of the configured source.
  void process(std::span<const float> samples, index_type first_index) noexcept;

  /// @brief Looks for events choosing the configured source from A and B.
  void process(std::span<const float> a, std::span<const float> b,
               index_type first_index) noexcept;

  /// @brief Channel whose signal is watched.
  [[nodiscard]] channel source() const noexcept {
    return condition_.source;
  }

  /// @brief Condition in use.
  [[nodiscard]] const trigger_condition& condition() const noexcept {
    return condition_;
  }

  /// @brief First absolute position that counts.
  [[nodiscard]] index_type armed_from() const noexcept {
    return armed_from_;
  }

  /// @brief Whether there are no stored events.
  [[nodiscard]] bool empty() const noexcept {
    return count_ == 0;
  }

  /// @brief Oldest stored event, or no value if there is none.
  [[nodiscard]] std::optional<double> oldest() const noexcept;

  /// @brief Removes the oldest stored event, if any.
  void pop() noexcept;

  /// @brief Removes every stored event.
  void clear() noexcept;

  /// @brief The underlying detector (for tests and diagnostics).
  [[nodiscard]] const dsp::trigger_detector& detector() const noexcept {
    return detector_;
  }

 private:
  /// Fewest slots of the event ring.
  static constexpr std::size_t MIN_EVENTS = 8;
  /// Most slots of the event ring, to bound the memory even for long
  /// histories and very fast crossings.
  static constexpr std::size_t MAX_EVENTS = 8192;

  /// Stores @p position if it is at or after armed_from().
  void store(double position) noexcept;

  dsp::trigger_detector detector_;
  trigger_condition condition_{};
  std::vector<double> events_;
  std::size_t head_ = 0;   ///< Slot of the oldest stored event.
  std::size_t count_ = 0;  ///< Events stored, up to events_.size().
  index_type armed_from_ = 0;
  bool has_condition_ = false;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SPECTRUM_TRIGGER_H
