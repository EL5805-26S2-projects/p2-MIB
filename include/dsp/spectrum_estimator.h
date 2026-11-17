/* Estimador espectral del método híbrido: ventana Blackman calibrada, FFT
 * real con relleno de ceros y chirp-z en las celdas más angostas que un bin,
 * con los valores complejos en la rejilla fina como salida.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25. El método se eligió en M2-01 y la forma del estimador en
 * las decisiones 1 a 3 de #25 (doc/design/analizador-metodo.md). Que el
 * objeto sea inmutable, que reciba las N muestras ya elegidas, que aplique
 * la calibración y que Z sea una constante suya lo eligió Isaac a partir de
 * alternativas presentadas.
 */

/**
 * @file spectrum_estimator.h
 * @brief Calibrated DTFT of a window on the fine grid of a view.
 */

#ifndef DSP_SPECTRUM_ESTIMATOR_H
#define DSP_SPECTRUM_ESTIMATOR_H

#include <complex>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "dsp/analysis_window.h"
#include "dsp/chirp_z.h"
#include "dsp/evaluation_plan.h"
#include "dsp/frequency_grid.h"
#include "dsp/real_fft.h"

namespace dsp {

/**
 * @class spectrum_estimator
 * @brief First stage of the hybrid method: the calibrated DTFT of N
 *        samples on the fine grid of a dsp::evaluation_plan.
 *
 * @details
 * compute() takes the N most recent samples, applies the Blackman
 * analysis_window and writes, for each fine point f_i of plan(),
 *
 *     out[i] = (2 / sum(w)) sum_{n=0}^{N-1} w[n] x[n] exp(-j 2 pi f_i n / F_s),
 *
 * so a sinusoid of amplitude A shows magnitude A at its frequency.  The
 * bins come from one real FFT of length real_fft_size(ZERO_PADDING_FACTOR
 * N) and the narrow cells from one dsp::chirp_z per segment.  The second
 * stage, one value per cell, is dsp::cell_peaks() with
 * plan().cell_offsets().
 *
 * DESIGN LORE: The object is immutable: a new view, F_s or N means a new
 * estimator, built outside the audio thread (it allocates and plans
 * FFTW).  compute() allocates nothing.  The caller chooses the samples
 * (history and hop are policy of the instrument) and owns the output, so
 * one estimator serves both channels.  The phase reference is the first
 * sample of the window for every fine point, bins and segments alike.
 */
class spectrum_estimator {
 public:
  using complex_type = std::complex<float>;

  /// @brief Z: the real FFT is at least Z N long (M2-01).
  static constexpr std::size_t ZERO_PADDING_FACTOR = 4;

  /**
   * @param grid           Cells of the view, with F_s.
   * @param window_length  N, samples per window; at least
   *                       analysis_window::MIN_LENGTH.
   * @throws std::invalid_argument if @p window_length is too short.
   * @throws std::bad_alloc or std::runtime_error if FFTW fails.
   */
  spectrum_estimator(const frequency_grid& grid, std::size_t window_length);

  spectrum_estimator(spectrum_estimator&&) noexcept = default;
  spectrum_estimator& operator=(spectrum_estimator&&) noexcept = default;
  spectrum_estimator(const spectrum_estimator&) = delete;
  spectrum_estimator& operator=(const spectrum_estimator&) = delete;
  ~spectrum_estimator() = default;

  /// @brief N, samples per window.
  [[nodiscard]] std::size_t window_length() const {
    return window_.size();
  }
  /// @brief Where the DTFT is evaluated and which cell each point feeds.
  [[nodiscard]] const evaluation_plan& plan() const {
    return plan_;
  }

  /**
   * @brief out = calibrated DTFT of @p samples on the fine grid.
   * @pre samples.size() == window_length(), out.size() == plan().size().
   *      Checked with assert().
   */
  void compute(std::span<const float> samples, std::span<complex_type> out);

 private:
  analysis_window window_;
  evaluation_plan plan_;
  float scale_;
  std::vector<float> windowed_;
  std::optional<real_fft> fft_;
  std::vector<chirp_z> chirps_;
  std::vector<complex_type> raw_;
};

}  // namespace dsp

#endif  // DSP_SPECTRUM_ESTIMATOR_H
