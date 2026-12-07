/* Compuerta de cuadros disparados del analizador de espectro: aplica los
 * modos inactivo, normal y único sobre los eventos del disparador y
 * entrega la primera ventana consecutiva posterior a cada disparo.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): separar la máquina de estados del disparo de la
 * producción de espectros, sin tocar la ruta inactiva del analizador.
 *
 * Modificación: eventos de scope_trigger y cuadro más reciente en modo
 * normal.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: Con histéresis 0 el ruido disparaba en la pendiente contraria
 * y la cola FIFO atrasaba los cuadros hasta la longitud del historial;
 * reutilizar el disparo adaptativo del osciloscopio (M1-02) resuelve ambos
 * sin duplicar su anillo de eventos (DRY).
 */

/**
 * @file spectrum_frame_gate.h
 * @brief State machine and window gating for triggered spectrum frames.
 */

#ifndef INSTRUMENTS_SPECTRUM_FRAME_GATE_H
#define INSTRUMENTS_SPECTRUM_FRAME_GATE_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "instruments/scope_trigger.h"
#include "instruments/spectrum_analyzer.h"

namespace instruments {

/**
 * @class spectrum_frame_gate
 * @brief Decides which triggered windows the analyzer may compute.
 *
 * @details
 * The events come from instruments::scope_trigger, the oscilloscope's
 * trigger: the same adaptive hysteresis and smoothing (NFR-7) and the same
 * sub-sample position (NFR-6).  A window starts at the first sample after
 * the crossing, so a frame only uses samples after its trigger event
 * (FR-15).
 *
 * - off: no window is produced.
 * - normal: the newest event whose window is complete, each event at most
 *   once.  Older pending events are skipped, so the frames follow the
 *   signal instead of lagging behind it.
 * - single: the first event after the arming; that window is retained
 *   until rearm().
 *
 * A window is handed over only when the history already contains every
 * sample of it, so a frame never mixes samples across a gap (NFR-2).
 *
 * No allocation outside prepare(); process() and next() do not lock or
 * throw.
 */
class spectrum_frame_gate {
 public:
  /// Absolute sample index, as in the sample histories.
  using index_type = std::int64_t;

  /// @brief One window to compute: [first, end).
  struct window {
    index_type first = 0;           ///< First sample after the crossing.
    index_type end = 0;             ///< One past the last sample.
    double trigger_position = 0.0;  ///< Crossing position (index+fraction).
  };

  /**
   * @brief Sizes the trigger and starts in the off mode.
   * @param sample_rate      F_s, in Hz.
   * @param history_seconds  How far back events must be kept.
   * @warning Allocates: call it from prepare().
   */
  void prepare(double sample_rate, double history_seconds);

  /**
   * @brief Applies the mode and condition, and arms when they change.
   *
   * Repeating the same settings keeps the pending events.  A new mode or
   * condition discards them and counts only events from @p arm_from on;
   * a new source also forgets what the trigger learned about the signal.
   *
   * @param mode       Trigger mode.
   * @param condition  Source channel, level and slope.
   * @param arm_from   First absolute position that counts after a change.
   */
  void configure(spectrum_trigger_mode mode, const trigger_condition& condition,
                 index_type arm_from);

  /**
   * @brief Looks for events in a block of the configured source.
   *
   * It runs in every mode, so the trigger is already settled when the user
   * leaves the off mode.
   *
   * @param a            Block of channel A.
   * @param b            Block of channel B, aligned with @p a.
   * @param first_index  Absolute index of a[0] and b[0].
   */
  void process(std::span<const float> a, std::span<const float> b,
               index_type first_index) noexcept;

  /**
   * @brief Next window that can be computed, if any.
   *
   * @param history_begin  Oldest sample still available.
   * @param history_end    One past the newest sample available.
   * @param window_length  Samples of the spectrum window (N).
   * @return The next window, or nothing while it is incomplete, no new
   *         event is available, or single mode already retained its frame.
   */
  [[nodiscard]] std::optional<window> next(index_type history_begin,
                                           index_type history_end,
                                           std::size_t window_length) noexcept;

  /// @brief In single mode, discards the retained frame and waits for an
  ///        event at or after @p arm_from; other modes are not affected.
  void rearm(index_type arm_from) noexcept;

  /// @brief Mode in use.
  [[nodiscard]] spectrum_trigger_mode mode() const noexcept {
    return mode_;
  }

  /// @brief Whether single mode already handed over its frame.
  [[nodiscard]] bool held() const noexcept {
    return held_;
  }

  /// @brief The trigger (for tests and diagnostics).
  [[nodiscard]] const scope_trigger& trigger() const noexcept {
    return trigger_;
  }

 private:
  /// Event chosen by the mode among those whose window lies in
  /// [history_begin, history_end).
  [[nodiscard]] std::optional<double> choose(
      index_type history_begin, index_type history_end,
      std::size_t window_length) const noexcept;

  /// Discards the pending events and counts those from @p arm_from on.
  void arm(index_type arm_from) noexcept;

  scope_trigger trigger_;
  spectrum_trigger_mode mode_ = spectrum_trigger_mode::off;
  trigger_condition condition_{};
  bool has_settings_ = false;
  bool held_ = false;
  /// Event of the last window handed over, so normal mode never repeats it.
  std::optional<double> last_used_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SPECTRUM_FRAME_GATE_H
