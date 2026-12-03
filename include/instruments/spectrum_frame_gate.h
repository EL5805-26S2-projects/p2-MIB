/* Compuerta de cuadros disparados del analizador de espectro: aplica los
 * modos inactivo, normal y único sobre los eventos de spectrum_trigger y
 * entrega la primera ventana consecutiva posterior a cada disparo.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): separar la máquina de estados del disparo de la
 * producción de espectros, sin tocar la ruta inactiva del analizador.
 */

/**
 * @file spectrum_frame_gate.h
 * @brief State machine and window gating for triggered spectrum frames.
 */

#ifndef INSTRUMENTS_SPECTRUM_FRAME_GATE_H
#define INSTRUMENTS_SPECTRUM_FRAME_GATE_H

#include <cstddef>
#include <optional>
#include <span>

#include "instruments/spectrum_analyzer.h"
#include "instruments/spectrum_trigger.h"

namespace instruments {

/**
 * @class spectrum_frame_gate
 * @brief Decides which triggered windows the analyzer may compute.
 *
 * @details
 * - off: no window is produced.
 * - normal: each trigger event produces one window, from the sample after
 *   the crossing on; the state re-arms itself for the next event.
 * - single: the first completed window is retained; later events are
 *   discarded until rearm().
 *
 * A window is handed over only when the history already contains every
 * sample of it.  Events whose window has fallen out of the history are
 * dropped, so a frame never mixes samples across a gap or starts before
 * its event (NFR-2).
 *
 * No allocation outside prepare(); process() and next() do not lock or
 * throw.
 */
class spectrum_frame_gate {
 public:
  /// Absolute sample index, as in dsp::trigger_detector.
  using index_type = spectrum_trigger::index_type;

  /// @brief One window to compute: [first, end).
  struct window {
    index_type first = 0;           ///< First sample after the crossing.
    index_type end = 0;             ///< One past the last sample.
    double trigger_position = 0.0;  ///< Crossing position (index+fraction).
  };

  /// @brief Allocates the event ring; call it from prepare().
  void prepare(std::size_t max_events);

  /**
   * @brief Applies the mode and condition, and arms when they change.
   *
   * @param mode       Trigger mode.
   * @param condition  Source channel, level and slope.
   * @param arm_from   First absolute position that counts after a change.
   */
  void configure(spectrum_trigger_mode mode, const trigger_condition& condition,
                 index_type arm_from);

  /// @brief Processes a block of both channels for trigger events.
  void process(std::span<const float> a, std::span<const float> b,
               index_type first_index) noexcept;

  /**
   * @brief Next window that can be computed, if any.
   *
   * @param history_begin  Oldest sample still available.
   * @param history_end    One past the newest sample available.
   * @param window_length  Samples of the spectrum window (N).
   * @return The next window, or nothing while it is incomplete, none is
   *         pending, or single mode already retained its frame.
   */
  [[nodiscard]] std::optional<window> next(index_type history_begin,
                                           index_type history_end,
                                           std::size_t window_length) noexcept;

  /// @brief Discards the retained frame and waits for an event after
  ///        @p arm_from.
  void rearm(index_type arm_from) noexcept;

  /// @brief Mode in use.
  [[nodiscard]] spectrum_trigger_mode mode() const noexcept {
    return mode_;
  }

  /// @brief Whether single mode already handed over its frame.
  [[nodiscard]] bool held() const noexcept {
    return held_;
  }

  /// @brief The trigger event source (for tests and diagnostics).
  [[nodiscard]] const spectrum_trigger& trigger() const noexcept {
    return trigger_;
  }

 private:
  spectrum_trigger trigger_;
  spectrum_trigger_mode mode_ = spectrum_trigger_mode::off;
  trigger_condition condition_{};
  bool has_settings_ = false;
  bool held_ = false;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SPECTRUM_FRAME_GATE_H
