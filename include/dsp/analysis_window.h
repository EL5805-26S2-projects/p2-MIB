/* Ventana de análisis de los instrumentos (Blackman clásica simétrica) con
 * su calibración de amplitud y su factor de resolución.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-03 (#24). Componente compartido por el analizador y el
 * espectrograma. La ventana, la calibración y c = 3,5 se eligieron en
 * M2-01 (doc/design/analizador-metodo.md); la forma de clase, la variante
 * simétrica y la ubicación de c las eligió Isaac a partir de alternativas
 * presentadas.
 */

/**
 * @file analysis_window.h
 * @brief Blackman analysis window with its amplitude calibration.
 */

#ifndef DSP_ANALYSIS_WINDOW_H
#define DSP_ANALYSIS_WINDOW_H

#include <cstddef>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class analysis_window
 * @brief Classic symmetric Blackman window of N samples, with the scale
 *        that shows a sinusoid of amplitude A with magnitude A.
 *
 * @details
 * w[n] = 0.42 - 0.5 cos(2 pi n / (N-1)) + 0.08 cos(4 pi n / (N-1)),
 * n = 0 ... N-1.  Both ends are zero and the window is symmetric.
 *
 * Calibration: a sinusoid of amplitude A at a frequency well inside
 * (0, F_s/2) gives a DTFT peak of A * sum(w) / 2 after windowing, so
 * multiplying the magnitude by amplitude_scale() = 2 / sum(w) shows A
 * (FR-13).  Scalloping between evaluation points is not handled here but
 * by the maximum per cell of the estimator.
 *
 * Resolution: a window of T seconds resolves RESOLUTION_FACTOR / T hertz,
 * that is, two equal tones that far apart show two maxima with at least
 * 3 dB between them, whatever their relative phase.
 *
 * DESIGN LORE: The variant and the factor are those measured in M2-01:
 * classic coefficients, symmetric form, c = 3.5, between the 2.80 that the
 * resolution needs and the 4.27 that the reaction time allows (see
 * doc/design/analizador-metodo.md).  Changing either invalidates that
 * evidence.  The coefficients are float, like the samples and FFTW; the
 * sum and the scale are computed in double from those same float
 * coefficients.  The object is immutable: it is built in configure() and
 * apply() never allocates.
 */
class analysis_window {
 public:
  /// @brief c: a window of T seconds resolves c / T hertz.
  static constexpr double RESOLUTION_FACTOR = 3.5;
  /// @brief Fewest samples of the window: the formula divides by N - 1.
  static constexpr std::size_t MIN_LENGTH = 3;

  /**
   * @brief Builds the window of @p length samples.
   * @throws std::invalid_argument if @p length < MIN_LENGTH.
   */
  explicit analysis_window(std::size_t length);

  /// @brief Number of samples, N.
  [[nodiscard]] std::size_t size() const {
    return coefficients_.size();
  }
  /// @brief The N coefficients w[n].
  [[nodiscard]] std::span<const float> coefficients() const {
    return coefficients_;
  }
  /// @brief Sum of the coefficients, sum(w).
  [[nodiscard]] double coherent_sum() const {
    return coherent_sum_;
  }
  /// @brief 2 / sum(w): turns a DTFT peak into the amplitude of the
  ///        sinusoid.
  [[nodiscard]] double amplitude_scale() const {
    return amplitude_scale_;
  }

  /**
   * @brief out[n] = in[n] * w[n].
   * @pre in.size() == out.size() == size().  Checked with assert().
   */
  void apply(std::span<const float> in, std::span<float> out) const;

  /// @brief Resolution, in Hz, of a window of @p seconds.
  [[nodiscard]] static constexpr double resolution_of(double seconds) {
    return RESOLUTION_FACTOR / seconds;
  }
  /// @brief Duration, in seconds, of the window that resolves @p hertz.
  [[nodiscard]] static constexpr double duration_for(double hertz) {
    return RESOLUTION_FACTOR / hertz;
  }

 private:
  std::vector<float> coefficients_;
  double coherent_sum_;
  double amplitude_scale_;
};

}  // namespace dsp

#endif  // DSP_ANALYSIS_WINDOW_H
