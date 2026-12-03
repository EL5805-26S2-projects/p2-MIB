/* Promedio de los espectros cruzado y de potencia de dos canales para
 * estimar la respuesta en frecuencia H = Sxy / Sxx.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03, FR-11, NFR-14). Promedio exponencial con
 * arranque rápido, elegido por Isaac frente a un promedio acumulado que no
 * seguiría los cambios de la ruta.
 */

/**
 * @file cross_spectrum_average.h
 * @brief Averaged cross and auto spectra, and the response they give.
 */

#ifndef DSP_CROSS_SPECTRUM_AVERAGE_H
#define DSP_CROSS_SPECTRUM_AVERAGE_H

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class cross_spectrum_average
 * @brief Averages S_xy = conj(X) Y and S_xx = |X|^2 over windows, point by
 *        point, and gives H = S_xy / S_xx.
 *
 * @details
 * Dividing averaged spectra, not averaging the ratios Y / X, is the
 * H1 estimator: noise in the output averages out of S_xy, and a window
 * where X is weak at some frequency weighs little instead of blowing up
 * the estimate.  The common factor of the windows (calibration, length)
 * cancels in the ratio.
 *
 * The k-th window is weighted max(1 / k, 1 / memory): the first windows
 * form a plain mean (fast start, no bias towards zero), and from then on
 * it is an exponential average whose memory is about @p memory windows,
 * so H follows a change of the system.
 *
 * Where S_xx is below MIN_INPUT_RATIO times its maximum, X carries no
 * energy (e.g. a tone at the input) and H is undefined; it is given as 0.
 *
 * resize() is the only call that allocates.  Not thread safe.
 */
class cross_spectrum_average {
 public:
  /// Relative power of X below which H is given as 0 (-100 dB).
  static constexpr double MIN_INPUT_RATIO = 1e-10;

  /**
   * @brief Sizes the averages for @p points values and forgets them.
   * @param points  Values per window.
   * @param memory  Windows in the exponential memory; at least 1.
   * @warning Allocates.
   */
  void resize(std::size_t points, double memory);

  /// @brief Forgets the averages.
  void reset() noexcept;

  /**
   * @brief Adds one window.
   * @param x  Spectrum of the input, size().
   * @param y  Spectrum of the output, size().
   */
  void add(std::span<const std::complex<float>> x,
           std::span<const std::complex<float>> y) noexcept;

  /// @brief h = S_xy / S_xx (0 where X has no energy); h.size() == size().
  void response(std::span<std::complex<float>> h) const noexcept;

  /// @brief Values per window.
  [[nodiscard]] std::size_t size() const noexcept {
    return sxx_.size();
  }

  /// @brief Windows added since the last reset.
  [[nodiscard]] std::size_t count() const noexcept {
    return count_;
  }

 private:
  std::vector<std::complex<double>> sxy_;
  std::vector<double> sxx_;
  std::size_t count_ = 0;
  double min_weight_ = 1.0;
};

}  // namespace dsp

#endif  // DSP_CROSS_SPECTRUM_AVERAGE_H
