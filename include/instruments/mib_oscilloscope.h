/* Osciloscopio de dos canales del grupo: historial de 10 s de A y B,
 * disparo con histéresis e instante refinado entre muestras, modos
 * inactivo, automático, normal y único, traza mín/máx por píxel o de banda
 * limitada, exploración con el instrumento detenido y autoescala.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M1.
 *
 * Modificación: historial de los últimos 10 s de A y B.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los cuadros se arman alrededor del disparo y se exploran con
 * el osciloscopio detenido, así que necesitan la señal reciente de ambos
 * canales (FR-6, FR-7, M1-01).
 *
 * Modificación: modos de disparo y armado del cuadro.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: render() entrega cuadros sincronizados con el disparo según
 * el modo inactivo, automático, normal o único, y rearm() vuelve a armar
 * el modo único (FR-8, NFR-16, M1-03).
 *
 * Modificación: instante de disparo refinado sobre la señal de banda
 * limitada.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la traza cruce el nivel a no más de 1 µs de la posición
 * del disparo en pantalla (NFR-6, M1-02).
 *
 * Modificación: exploración del historial con el osciloscopio detenido.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Detenido, el último cuadro se vuelve a dibujar con las
 * escalas y desplazamientos nuevos sobre el historial congelado (FR-6,
 * FR-7, M1-03).
 *
 * Modificación: autoescala.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: autoscale() propone escalas, posición vertical y nivel de
 * disparo a partir de la señal reciente (FR-9, NFR-8, M1-06).
 *
 * Modificación: descripción del encabezado, que todavía decía «esqueleto
 * inicial».
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: el encabezado describía la clase vacía de M0 y no lo que
 * hace el instrumento terminado.
 */

/**
 * @file mib_oscilloscope.h
 * @brief The group's two-channel oscilloscope.
 */

#ifndef INSTRUMENTS_MIB_OSCILLOSCOPE_H
#define INSTRUMENTS_MIB_OSCILLOSCOPE_H

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "dsp/sample_history.h"
#include "dsp/windowed_sinc_interpolator.h"
#include "instruments/oscilloscope.h"
#include "instruments/scope_autoscaler.h"
#include "instruments/scope_trace_builder.h"
#include "instruments/scope_trigger.h"

namespace instruments {

/**
 * @class mib_oscilloscope
 * @brief The group's oscilloscope; make_oscilloscope() creates it.
 *
 * @details
 * @par Signal
 * Keeps the last HISTORY_SECONDS of channels A and B in one
 * dsp::sample_history per channel.  Both histories receive the same
 * number of samples on every push(), so the sample with absolute index n
 * of A and the one of B were taken at the same instant t = n / F_s.  The
 * trigger (scope_trigger) watches the source channel as the samples
 * arrive.
 *
 * @par Screen geometry
 * Every frame has a reference instant r (a trigger event, or a free-run
 * instant) at trace time 0.  With S = 10 * s/div the width of the screen
 * in seconds, its edges are, in seconds from r:
 *
 *   left  = horizontal_position - trigger_position * S
 *   right = left + S
 *
 * and in samples r + left * F_s and r + right * F_s.  A frame can be
 * completed when the history reaches K samples beyond the right edge
 * (K = half width of the interpolator).
 *
 * @par Trigger instant
 * The trigger finds each crossing with a straight line between two
 * samples; when a frame is drawn, the crossing is refined on the
 * band-limited signal (dsp::refine_crossing()), so the trace crosses the
 * level at time 0 within 1 µs (NFR-6).
 *
 * @par Trigger modes (render())
 * - off: free run, the screen ends at the newest complete sample; a new
 *   frame after every push().
 * - automatic: the newest event whose frame can be completed; if none
 *   has appeared for FREE_RUN_PERIOD_SECONDS of signal, a free-run frame,
 *   so there is always a frame every 50 ms of signal (NFR-16).
 * - normal: only frames of events; without events the last frame stays.
 * - single: the first event after arming; then the frame stays until
 *   rearm().
 *
 * @par Exploring the history
 * horizontal_position moves the screen along the history: a negative
 * value looks up to HISTORY_SECONDS into the past (FR-6), both running
 * and stopped.  Parts of the screen outside the history are left without
 * trace.
 *
 * @par Stopped
 * While stopped (scope_settings::running false) the histories are frozen:
 * push() ignores new samples, and render() only produces a frame when the
 * settings change, drawing the last frame again around its own reference
 * with the new scales and displacements (FR-7).  When the oscilloscope
 * runs again the histories start over (see configure()).
 */
class mib_oscilloscope final : public oscilloscope {
 public:
  /// Seconds of signal the user can explore (FR-6 asks for at least 10).
  static constexpr double HISTORY_SECONDS = 10.0;
  /// Extra seconds kept beyond HISTORY_SECONDS, so a screen that ends at
  /// the oldest explorable instant still has the samples the interpolation
  /// kernel reads around it.
  static constexpr double HISTORY_MARGIN_SECONDS = 0.5;
  /// In automatic mode, signal time without a new event after which a
  /// free-run frame is made.  Half of the 50 ms of NFR-16, because the
  /// check only happens when render() is called, i.e. after some block:
  /// with blocks shorter than 25 ms the frames stay under 50 ms apart.
  static constexpr double FREE_RUN_PERIOD_SECONDS = 0.025;

  /**
   * @brief Sizes the histories for @p sample_rate and discards any signal
   *        received before.
   * @param sample_rate  Sampling rate F_s, in Hz; finite and positive.
   * @throws std::invalid_argument if @p sample_rate is not finite and
   *         positive.
   */
  void prepare(double sample_rate) override;

  /**
   * @brief Applies @p settings from now on.
   *
   * Going from stopped to running empties the histories, so the signal
   * received after the restart is never joined to the old one.
   * @param settings  New settings (copied).
   */
  void configure(const scope_settings& settings) override;

  /**
   * @brief Appends the next samples of A and B to the histories.
   *
   * Ignored while stopped.
   * @param a  Samples of channel A.
   * @param b  Samples of channel B, as many as @p a.
   */
  void push(std::span<const float> a, std::span<const float> b) override;

  /**
   * @brief Hands over the frame for the current mode, if it changed.
   * @param frame  Filled when the function returns true; untouched
   *               otherwise.
   * @return True if a new frame was produced (see the class description).
   */
  bool render(scope_frame& frame) override;

  /**
   * @brief Proposes scales, vertical positions and trigger level for the
   *        recent signal (see scope_autoscaler); does not apply them.
   * @return The proposal; the current settings if there is no signal.
   */
  [[nodiscard]] scope_settings autoscale() override;

  /**
   * @brief Waits again for a trigger event in single mode.
   *
   * Events before this call do not count; the current frame stays until
   * the next event.
   */
  void rearm() override;

  /**
   * @brief Recent samples of channel @p c (operation added to the
   *        interface, CON-2).
   * @param c  Channel A or B.
   * @return The history of that channel; index n was taken at n / F_s
   *         after the last prepare() or restart.
   */
  [[nodiscard]] const dsp::sample_history& history(channel c) const noexcept {
    return history_[index(c)];
  }

  /// @brief Sampling rate given to prepare(), in Hz (0 before it).
  [[nodiscard]] double sample_rate() const noexcept {
    return sample_rate_;
  }

 private:
  /// Reference instant chosen for a frame.
  struct frame_choice {
    double reference = 0.0;  ///< Absolute position of trace time 0.
    bool triggered = false;  ///< Whether it is a trigger event.
  };

  /// Screen edges relative to the reference, in samples.
  struct screen_offsets {
    double left = 0.0;   ///< Left edge minus reference.
    double right = 0.0;  ///< Right edge minus reference.
  };

  /// Screen edges for the current settings.
  [[nodiscard]] screen_offsets offsets() const noexcept;

  /// Latest reference position whose frame can be completed now.
  [[nodiscard]] double completion_limit(
      const screen_offsets& screen) const noexcept;

  /// Reference for the current mode, or nothing if no new frame is due.
  [[nodiscard]] std::optional<frame_choice> choose_reference(
      const screen_offsets& screen) const noexcept;

  /// Builds the traces of every visible channel around @p choice.
  void build_frame(const frame_choice& choice, const screen_offsets& screen,
                   scope_frame& frame);

  /// Waits for a new event in single mode from the newest sample on.
  void arm_single() noexcept;

  /// Index of the next sample (both histories advance together).
  [[nodiscard]] std::int64_t end_index() const noexcept {
    return history_[0].end_index();
  }

  /// Sampling rate F_s given to prepare(), in Hz.
  double sample_rate_ = 0.0;
  /// Settings given to configure().
  scope_settings settings_;
  /// Recent samples of A and B, indexed with index(channel).
  std::array<dsp::sample_history, CHANNEL_COUNT> history_;
  /// Band-limited interpolator shared by the traces (64 KiB table).
  dsp::windowed_sinc_interpolator interpolator_;
  /// Builds the trace of each channel.
  scope_trace_builder builder_;
  /// Trigger events of the source channel.
  scope_trigger trigger_;
  /// Proposes the autoscale settings.
  scope_autoscaler autoscaler_;

  /// Whether a frame was handed over since prepare() or a restart.
  bool has_frame_ = false;
  /// Reference and kind of the last frame handed over.
  frame_choice last_;
  /// end_index() when the last frame was handed over.
  std::int64_t last_frame_end_ = 0;
  /// Settings changed since the last frame.
  bool dirty_ = true;
  /// Single mode already handed over its frame.
  bool single_done_ = false;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_OSCILLOSCOPE_H
