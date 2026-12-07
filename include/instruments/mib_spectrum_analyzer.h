/* Analizador de espectro de dos canales del grupo: magnitud calibrada de
 * X, Y o ambos en los puntos de la vista lineal o logarítmica, disparo
 * normal y único, fase referida al instante de disparo y respuesta en
 * frecuencia H = Y/X promediada.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M2 y M3.
 *
 * Modificación: producción de cuadros de X, Y y ambos.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26 (M2-05). Historial de M1 por canal, un cuadro por
 * múltiplo del avance, ceros antes de la primera muestra, cuadro inmediato
 * al reconfigurar, solo los canales que pide la cantidad y sin H ni
 * disparo hasta M3: decisiones 1 a 6 de #26, elegidas por Isaac a partir
 * de alternativas presentadas.
 *
 * Modificación: disparador en los modos normal y único.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): componer spectrum_frame_gate con el analizador
 * sin cambiar su ruta inactiva ni la interfaz de instruments.
 *
 * Modificación: fase de X y Y referida al instante de disparo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02, FR-14, NFR-13): los cuadros disparados llevan la
 * fase de dsp::trigger_phases; sin disparo siguen sin fase.  El instante
 * se refina con dsp::refine_crossing, como en el osciloscopio (NFR-6).
 *
 * Modificación: respuesta en frecuencia H de la ruta.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03, FR-11, NFR-14): la cantidad H delega en
 * response_estimator, con o sin disparo.
 *
 * Modificación: H con disparo promedia todas las ventanas posteriores al
 * disparo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #36 (M3-06): con una ventana por render() el modo normal
 * quedaba al borde de NFR-14 a 16 kHz y el único entregaba H de una sola
 * ventana (19 dB de error); Isaac eligió promediar todas las ventanas que
 * empiezan después del primer disparo desde el armado.
 *
 * Modificación: descripción del encabezado, que todavía decía «esqueleto
 * inicial».
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: el encabezado describía la clase vacía de M0 y no lo que
 * hace el instrumento terminado.
 */

/**
 * @file mib_spectrum_analyzer.h
 * @brief The group's two-channel spectrum analyzer.
 */

#ifndef INSTRUMENTS_MIB_SPECTRUM_ANALYZER_H
#define INSTRUMENTS_MIB_SPECTRUM_ANALYZER_H

#include <array>
#include <complex>
#include <optional>
#include <span>
#include <vector>

#include "dsp/frequency_grid.h"
#include "dsp/sample_history.h"
#include "dsp/spectrum_estimator.h"
#include "dsp/windowed_sinc_interpolator.h"
#include "instruments/response_estimator.h"
#include "instruments/spectrum_analyzer.h"
#include "instruments/spectrum_analyzer_policy.h"
#include "instruments/spectrum_frame_gate.h"

namespace instruments {

/**
 * @class mib_spectrum_analyzer
 * @brief The group's spectrum analyzer; make_spectrum_analyzer() creates
 *        it.
 *
 * @details
 * push() only stores the samples of A and B in a dsp::sample_history per
 * channel, sized in prepare() with
 * spectrum_analyzer_policy::history_length().  render() computes at most
 * one frame: the window of N samples that ends at the newest multiple of
 * the hop (both from spectrum_analyzer_policy::timing_for()), counted
 * with the absolute index of the history.  A frame is handed over when a
 * new hop boundary was reached or the settings changed since the last
 * one.  Samples before the first one pushed count as zero, so frames come
 * from the first hop on, while the history fills.
 *
 * Each channel's frame is dsp::spectrum_estimator followed by
 * dsp::cell_peaks: the magnitude of each point is the largest calibrated
 * magnitude in its cell.  Only the channels the quantity needs are
 * computed: X for input, Y for output, both for both.
 *
 * Until milestone M3: the response H gives no frame, the trigger modes
 * normal and single behave as off, rearm() does nothing, and every frame
 * has phase 0, phase_valid = false and triggered = false.
 *
 * The paragraph above describes M2.  Issue #31 implements the trigger part
 * of M3: the modes normal and single produce frames only from a window
 * after a trigger event, rearm() waits for the next event in single mode,
 * and triggered frames say so; the response H still gives no frame.  The
 * events come from the oscilloscope's trigger (spectrum_frame_gate), and
 * normal mode shows the newest triggered window.  Issue #32 gives the
 * triggered frames of X and Y their phase at the trigger instant
 * (dsp::trigger_phases) and phase_valid = true.  Issue #33 adds the
 * response H (response_estimator): untriggered, every window of H up to
 * the newest hop boundary is averaged and a frame is handed over when new
 * windows came in; triggered, only the windows after a trigger event.  Its
 * phase is always valid.  A change of quantity or trigger mode restarts
 * the average.  Triggered (#36), H waits for the first trigger event
 * after arming and then averages every window that starts after it: in
 * normal mode a frame per hop, as untriggered; in single mode one frame,
 * once the average holds its whole memory, kept until rearm().
 *
 * DESIGN LORE: Frames end at multiples of the hop, not at the newest
 * sample, so they do not depend on how the samples are split into push()
 * calls: the evaluation harness and the application see the same frames,
 * and they are those of the study in doc/design/analizador-metodo.md
 * (NFR-15, NFR-16).  configure() rebuilds the estimator only when the
 * view, P or the axis change, outside the audio thread (NFR-1); render()
 * and push() allocate nothing once the frame vectors have their size.
 */
class mib_spectrum_analyzer final : public spectrum_analyzer {
 public:
  /// @throws std::invalid_argument if @p sample_rate is not finite and
  ///         positive.
  void prepare(double sample_rate) override;
  void configure(const spectrum_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  bool render(spectrum_frame& frame) override;
  void rearm() override;

  /// @brief Position of the trigger of the last frame handed over, in
  ///        samples (index + fraction), or no value when that frame was not
  ///        triggered.
  [[nodiscard]] std::optional<double> trigger_position() const noexcept {
    return last_trigger_position_;
  }

 private:
  /// Index into history_ of each channel.
  static constexpr std::size_t CHANNEL_A = 0;
  static constexpr std::size_t CHANNEL_B = 1;

  /// Builds the grid, timing, estimator and buffers for settings_ and
  /// sample_rate_.
  void rebuild();

  /// Fills @p points with the spectrum of @p channel for the window that
  /// ends at sample @p end; with a @p trigger position, also the phases at
  /// that instant (otherwise 0).
  void compute_channel(std::size_t channel, dsp::sample_history::index_type end,
                       std::vector<spectrum_point>& points,
                       std::optional<double> trigger = std::nullopt);

  /// Fills @p frame from the next window of the trigger gate.
  bool render_triggered(spectrum_frame& frame);

  /// Untriggered frame of the response H.
  bool render_response(spectrum_frame& frame);

  /// Frame of the response H with the trigger in normal or single mode.
  bool render_triggered_response(spectrum_frame& frame);

  /// Forgets the triggered measurement of H (new settings or rearm).
  void restart_response() noexcept;

  /// Fills @p frame with the current average of H.
  void fill_response(spectrum_frame& frame);

  /// Crossing of @p window refined on the band-limited source signal.
  [[nodiscard]] double refined_trigger(
      const spectrum_frame_gate::window& window) const noexcept;

  double sample_rate_ = 0.0;
  spectrum_settings settings_;
  std::array<dsp::sample_history, CHANNEL_COUNT> history_;

  // Derived from settings_ and sample_rate_ by rebuild().
  std::optional<dsp::frequency_grid> grid_;
  spectrum_analyzer_policy::timing timing_{};
  std::optional<dsp::spectrum_estimator> estimator_;
  std::vector<float> window_;               ///< N samples of one channel.
  std::vector<std::complex<float>> fine_;   ///< Values on the fine grid.
  std::vector<std::complex<float>> cells_;  ///< One value per point.
  std::vector<std::size_t> peaks_;  ///< Fine point chosen for each point.
  std::vector<float> phases_;       ///< Phase of each point, in degrees.

  /// End index of the last frame handed over; none before the first.
  std::optional<dsp::sample_history::index_type> last_end_;
  /// True when the settings changed since the last frame handed over.
  bool dirty_ = true;

  /// Trigger state machine and frame gating (FR-15).
  spectrum_frame_gate gate_;
  /// Band-limited signal for the refinement of the trigger instant.
  dsp::windowed_sinc_interpolator interpolator_;
  /// Average of the response H (FR-11).
  response_estimator response_;
  /// First sample after the trigger event that starts a triggered H.
  std::optional<dsp::sample_history::index_type> response_start_;
  /// Whether single mode already handed over its frame of H.
  bool response_held_ = false;
  /// Position of the trigger of the last triggered frame.
  std::optional<double> last_trigger_position_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_SPECTRUM_ANALYZER_H
