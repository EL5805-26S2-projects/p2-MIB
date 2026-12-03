/* Estimación de la respuesta en frecuencia H de la ruta a partir de los
 * historiales de A y B: ventana propia, puesta al día de las ventanas
 * pendientes y promedio de espectros cruzados.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03, FR-11, FR-14, NFR-14). Separar H del analizador
 * (una responsabilidad por clase); la ventana mínima de 0,5 s, el
 * promedio de unos 2 s y la puesta al día en render() los eligió Isaac a
 * partir de las mediciones presentadas.
 *
 * Modificación: ventanas posteriores a un instante y promedio asentado.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #36 (M3-06): con disparo, H promedia todas las ventanas que
 * empiezan después del disparo, y el modo único espera a que el promedio
 * se asiente; con una sola ventana el error llegaba a 19 dB.
 */

/**
 * @file response_estimator.h
 * @brief The frequency response H of the processing path, from A and B.
 */

#ifndef INSTRUMENTS_RESPONSE_ESTIMATOR_H
#define INSTRUMENTS_RESPONSE_ESTIMATOR_H

#include <complex>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "dsp/cross_spectrum_average.h"
#include "dsp/frequency_grid.h"
#include "dsp/sample_history.h"
#include "dsp/spectrum_estimator.h"
#include "instruments/spectrum_analyzer.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace instruments {

/**
 * @class response_estimator
 * @brief Averages H = S_xy / S_xx over windows of A and B and evaluates it
 *        on the points of a view.
 *
 * @details
 * The window comes from spectrum_analyzer_policy::response_timing_for():
 * at least 0.5 s, because the path delays B and a short window of B no
 * longer sees the samples of the window of A (NFR-14).  Each window goes
 * through its own dsp::spectrum_estimator, and dsp::cross_spectrum_average
 * keeps S_xy and S_xx on the fine grid.  The value of each point is that
 * of the fine point nearest to its frequency, not the largest of its cell
 * as for X and Y: H is smooth, so there is no scalloping to bound, and a
 * delay turns its phase by hundreds of degrees across a wide cell (9.5 ms
 * gives 205 degrees over 24 Hz), so the phase must be taken at the point
 * itself.
 *
 * catch_up() averages every window that ends at a multiple of the hop,
 * from the last one averaged up to the newest sample, skipping those no
 * longer in the history.  So H does not depend on how often render() is
 * called nor on how the samples were split into push() calls.  Triggered,
 * the analyzer passes the first sample after the trigger event, and only
 * windows that start there or later are averaged (FR-15).  settled() says
 * when the average holds as many windows as its memory, which is when the
 * single mode hands over its frame.
 *
 * The phase of H compares B with A, so it needs no trigger (FR-14).
 * rebuild() allocates; the other calls do not.  Not thread safe.
 */
class response_estimator {
 public:
  using index_type = dsp::sample_history::index_type;

  /**
   * @brief Prepares the window, estimator and average for @p grid, and
   *        forgets the average.
   * @warning Allocates and plans FFTW: call it outside the audio thread.
   */
  void rebuild(const dsp::frequency_grid& grid);

  /// @brief Forgets the average and the windows already averaged.
  void reset() noexcept;

  /**
   * @brief Averages the pending windows ending at most at @p end.
   * @param a      History of channel A.
   * @param b      History of channel B, aligned with @p a.
   * @param end    One past the newest sample to use.
   * @param first  Earliest first sample of a window (e.g. the sample after
   *               a trigger event); 0 for any.
   * @return Windows added.
   */
  std::size_t catch_up(const dsp::sample_history& a,
                       const dsp::sample_history& b, index_type end,
                       index_type first = 0);

  /**
   * @brief Averages the window [end - N, end).
   * @return False if it is not in the histories (nothing is added).
   */
  bool add_window(const dsp::sample_history& a, const dsp::sample_history& b,
                  index_type end);

  /**
   * @brief Writes H on the points: gain and phase in degrees.
   * @param frequencies  Frequencies of the points of the view.
   * @param points       Receives one point per frequency.
   */
  void fill(std::span<const double> frequencies,
            std::vector<spectrum_point>& points);

  /// @brief Samples per window (N of H).
  [[nodiscard]] std::size_t window_length() const noexcept {
    return timing_.window_length;
  }

  /// @brief Samples between consecutive windows.
  [[nodiscard]] std::size_t hop_length() const noexcept {
    return timing_.hop_length;
  }

  /// @brief Windows in the average since the last reset.
  [[nodiscard]] std::size_t count() const noexcept {
    return average_.count();
  }

  /// @brief Whether the average holds as many windows as its memory
  ///        (spectrum_analyzer_policy::RESPONSE_MEMORY_SECONDS).
  [[nodiscard]] bool settled() const noexcept {
    return count() >= memory_windows_;
  }

 private:
  spectrum_analyzer_policy::timing timing_{};
  std::optional<dsp::spectrum_estimator> estimator_;
  std::vector<float> window_a_;
  std::vector<float> window_b_;
  std::vector<std::complex<float>> x_;
  std::vector<std::complex<float>> y_;
  std::vector<std::complex<float>> h_;
  /// Fine point nearest to each point of the view.
  std::vector<std::size_t> nearest_;
  dsp::cross_spectrum_average average_;
  /// End of the last window averaged by catch_up(); none after a reset.
  std::optional<index_type> last_end_;
  /// Windows in the memory of the average.
  std::size_t memory_windows_ = 1;
};

}  // namespace instruments

#endif  // INSTRUMENTS_RESPONSE_ESTIMATOR_H
