/* Interpolador de banda limitada: evalúa una señal muestreada en cualquier
 * instante con la fórmula de reconstrucción del teorema de muestreo,
 * truncada con una ventana de Kaiser y precalculada en una tabla.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Con menos muestras que pixeles en pantalla, la traza debe
 * seguir la señal continua de banda limitada con error menor al 1 % hasta
 * 0,4 Fs (NFR-4, M1-05); el refinamiento del disparo usa el mismo
 * interpolador (NFR-6).
 */

/**
 * @file windowed_sinc_interpolator.h
 * @brief Band-limited interpolation with a Kaiser-windowed sinc kernel.
 */

#ifndef DSP_WINDOWED_SINC_INTERPOLATOR_H
#define DSP_WINDOWED_SINC_INTERPOLATOR_H

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "dsp/sample_history.h"

namespace dsp {

/**
 * @class windowed_sinc_interpolator
 * @brief Evaluates x(t) between samples as
 *        x(t) = sum_n x[n] h(t - n), with h(t) = sinc(t) w(t / K).
 *
 * @details
 * The sampling theorem says that a signal without components above F_s/2
 * is rebuilt exactly from its samples by
 *
 *   x(t) = sum over all n of x[n] sinc(t - n),  sinc(u) = sin(pi u)/(pi u)
 *
 * (t in samples).  The sum is infinite, so it is cut to the 2K samples
 * nearest to t and the sinc is multiplied by a Kaiser window w(t / K),
 * which goes smoothly to 0 at |t| = K instead of cutting it abruptly (an
 * abrupt cut adds ripples to the frequency response).
 *
 * Accuracy: with K = 16 and beta = 8 the frequency response stays flat up
 * to about 0.42 F_s; for sines up to 0.4 F_s the error measured is about
 * 1e-4 of the amplitude, a hundred times below the 1 % of NFR-4.
 *
 * Speed: h is precomputed at PHASES fractional offsets per sample and
 * linearly interpolated between them, so a point costs 2K multiply-adds
 * and no sin() or Bessel function.  Each row of the table is normalized
 * to sum 1, so a constant signal comes out exactly constant.
 *
 * Since sinc(k) = 0 for every integer k != 0, the kernel is 1 at offset 0
 * and 0 at the other samples: at integer positions the interpolation
 * returns the samples themselves.
 *
 * The table is built in the constructor (allocates); interpolate() does
 * not allocate, lock or throw.  The object is read-only after
 * construction, so it can be shared by both channels.
 */
class windowed_sinc_interpolator {
 public:
  /// Samples used on each side of the point (K).
  static constexpr std::size_t DEFAULT_HALF_WIDTH = 16;
  /// Shape parameter of the Kaiser window (about 80 dB of attenuation).
  static constexpr double DEFAULT_BETA = 8.0;
  /// Fractional offsets tabulated per sample.
  static constexpr std::size_t DEFAULT_PHASES = 512;

  /**
   * @brief Builds the kernel table.
   * @param half_width  K: samples used on each side; at least 1.
   * @param beta        Kaiser shape parameter; larger means a smoother
   *                    window (less ripple, wider transition band).
   * @param phases      Fractional offsets tabulated per sample; at least 1.
   * @warning Allocates (2K * (phases + 1) floats, 64 KiB by default).
   */
  explicit windowed_sinc_interpolator(
      std::size_t half_width = DEFAULT_HALF_WIDTH, double beta = DEFAULT_BETA,
      std::size_t phases = DEFAULT_PHASES);

  /// @brief K: samples used on each side of the point.
  [[nodiscard]] std::size_t half_width() const noexcept {
    return half_width_;
  }

  /**
   * @brief The continuous kernel h(t) = sinc(t) w(t / K), not normalized.
   * @param t  Offset from the sample, in samples.
   * @return h(t); 0 for |t| >= K.
   */
  [[nodiscard]] double kernel(double t) const noexcept;

  /**
   * @brief Value of the signal at a fractional position.
   *
   * @tparam Accessor  Callable as float(std::int64_t index).
   * @param sample           Returns the sample with a given index.
   * @param available_begin  First index that exists.
   * @param available_end    One past the last index that exists.  Taps on
   *                         missing samples count as 0, so near the ends
   *                         of the signal the result is attenuated; the
   *                         caller keeps K samples of margin to avoid it.
   * @param position         Where to evaluate, in samples (index units).
   * @return The interpolated value; 0 if @p position is not finite.
   */
  template <typename Accessor>
  [[nodiscard]] float interpolate(Accessor&& sample,
                                  std::int64_t available_begin,
                                  std::int64_t available_end,
                                  double position) const noexcept {
    if (!std::isfinite(position)) {
      return 0.0f;  // floor() of NaN or inf has no integer index
    }
    const double base_floor = std::floor(position);
    const double fraction = position - base_floor;  // in [0, 1)
    // Taps j = 0 .. 2K-1 read the samples n = floor(t) - K + 1 + j.
    const auto first = static_cast<std::int64_t>(base_floor) -
                       static_cast<std::int64_t>(half_width_) + 1;
    // Row of the table for this fraction, and the weight of the next row.
    const double row_position = fraction * static_cast<double>(phases_);
    const auto row = static_cast<std::size_t>(row_position);
    const double blend = row_position - static_cast<double>(row);
    const float* h0 = &table_[row * taps_];
    const float* h1 = h0 + taps_;  // row + 1 exists: there are phases + 1

    double sum = 0.0;
    for (std::size_t j = 0; j < taps_; ++j) {
      const std::int64_t n = first + static_cast<std::int64_t>(j);
      if (n < available_begin || n >= available_end) {
        continue;  // missing sample: contributes 0
      }
      const double h = h0[j] + blend * (h1[j] - h0[j]);
      sum += h * sample(n);
    }
    return static_cast<float>(sum);
  }

  /**
   * @brief Value of a history at an absolute fractional position.
   * @param history   Source of the samples.
   * @param position  Absolute position, in samples.
   * @return The interpolated value (taps outside the history count as 0).
   */
  [[nodiscard]] float interpolate(const sample_history& history,
                                  double position) const noexcept;

  /**
   * @brief Value of a contiguous array at a fractional position.
   * @param samples   The samples; element i has index i.
   * @param position  Position, in samples.
   * @return The interpolated value (taps outside the array count as 0).
   */
  [[nodiscard]] float interpolate(std::span<const float> samples,
                                  double position) const noexcept;

 private:
  /// K.
  std::size_t half_width_;
  /// Kaiser shape parameter.
  double beta_;
  /// Fractional offsets tabulated per sample.
  std::size_t phases_;
  /// 2K: coefficients per row.
  std::size_t taps_;
  /// (phases_ + 1) rows of taps_ coefficients; row p is for fraction
  /// p / phases_, normalized to sum 1.
  std::vector<float> table_;
};

}  // namespace dsp

#endif  // DSP_WINDOWED_SINC_INTERPOLATOR_H
