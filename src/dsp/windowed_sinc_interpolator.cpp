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
 * @file windowed_sinc_interpolator.cpp
 * @brief Kernel, Kaiser window and table of the interpolator.
 */

#include "dsp/windowed_sinc_interpolator.h"

#include <algorithm>
#include <numbers>

namespace dsp {

namespace {

/**
 * @brief Modified Bessel function of the first kind and order 0, I0(x).
 *
 * @details
 * The Kaiser window needs I0.  C++17 has std::cyl_bessel_i, but libc++
 * (Clang's standard library) does not provide it, so it is computed with
 * its power series, which works with any compiler:
 *
 *   I0(x) = sum_{k >= 0} ((x / 2)^k / k!)^2
 *
 * Each term is the previous one times (x / 2)^2 / k^2, so no power or
 * factorial is computed.  The terms are positive and decrease quickly
 * once k > x / 2; the sum stops when a term no longer changes it (below
 * 1e-12 of the sum).  For the beta used here (8) it takes about 25 terms.
 *
 * @param x  Argument (here 0 <= x <= beta).
 * @return I0(x).
 */
double bessel_i0(double x) noexcept {
  const double quarter_x2 = (x / 2.0) * (x / 2.0);
  double term = 1.0;
  double sum = 1.0;
  for (int k = 1; k < 200; ++k) {
    term *= quarter_x2 / (static_cast<double>(k) * k);
    sum += term;
    if (term < sum * 1e-12) {
      break;
    }
  }
  return sum;
}

/**
 * @brief sinc(u) = sin(pi u) / (pi u), with sinc(0) = 1.
 * @param u  Argument, in samples.
 * @return sinc(u).
 */
double sinc(double u) noexcept {
  if (std::fabs(u) < 1e-12) {
    return 1.0;  // the limit of sin(pi u) / (pi u) at u = 0
  }
  const double pu = std::numbers::pi * u;
  return std::sin(pu) / pu;
}

}  // namespace

/**
 * @brief Builds the table of the normalized kernel.
 *
 * @details
 * Row p corresponds to a point at fraction f = p / phases after sample
 * floor(t).  Its tap j multiplies the sample n = floor(t) - K + 1 + j,
 * which is at offset
 *
 *   t - n = f + K - 1 - j,   j = 0 .. 2K - 1,
 *
 * i.e. from f + K - 1 (oldest sample) down to f - K (newest).  The row
 * holds h at those offsets, divided by their sum: then the 2K weights add
 * up to 1, so a constant signal is reproduced exactly (gain 1 at 0 Hz),
 * which also removes most of the small gain error that the truncation
 * leaves at low frequencies.
 *
 * There are phases + 1 rows: row phases (f = 1) is row 0 moved one sample,
 * and having it lets interpolate() blend row p with row p + 1 without
 * checking the end of the table.
 *
 * The values are computed in double and stored as float: float keeps 7
 * digits, far more than the 1e-4 accuracy of the interpolation.
 *
 * @param half_width  K (at least 1).
 * @param beta        Kaiser shape parameter.
 * @param phases      Fractional offsets per sample (at least 1).
 */
windowed_sinc_interpolator::windowed_sinc_interpolator(std::size_t half_width,
                                                       double beta,
                                                       std::size_t phases)
    : half_width_(std::max<std::size_t>(half_width, 1)),
      beta_(beta),
      phases_(std::max<std::size_t>(phases, 1)),
      taps_(2 * half_width_),
      table_((phases_ + 1) * taps_) {
  const auto k = static_cast<double>(half_width_);
  for (std::size_t p = 0; p <= phases_; ++p) {
    const double fraction =
        static_cast<double>(p) / static_cast<double>(phases_);
    float* row = &table_[p * taps_];
    double total = 0.0;
    for (std::size_t j = 0; j < taps_; ++j) {
      const double offset = fraction + k - 1.0 - static_cast<double>(j);
      const double h = kernel(offset);
      row[j] = static_cast<float>(h);
      total += h;
    }
    // Normalize to sum 1 (gain 1 at DC).  The sum is about 1 already, so
    // this only corrects the small error left by the truncation.
    for (std::size_t j = 0; j < taps_; ++j) {
      row[j] = static_cast<float>(row[j] / total);
    }
  }
}

/**
 * @brief h(t) = sinc(t) * I0(beta sqrt(1 - (t/K)^2)) / I0(beta).
 *
 * @details
 * The second factor is the Kaiser window w(u) with u = t / K in [-1, 1]:
 * 1 at the centre, decreasing smoothly to 1 / I0(beta) at the edges
 * (about 4e-4 for beta = 8), and 0 outside.  Larger beta gives a smoother
 * window: less ripple in the frequency response but a wider transition
 * band around F_s / 2.
 *
 * @param t  Offset from the sample, in samples.
 * @return h(t), not normalized; 0 for |t| >= K.
 */
double windowed_sinc_interpolator::kernel(double t) const noexcept {
  const auto k = static_cast<double>(half_width_);
  if (std::fabs(t) >= k) {
    return 0.0;
  }
  const double u = t / k;
  const double window =
      bessel_i0(beta_ * std::sqrt(1.0 - u * u)) / bessel_i0(beta_);
  return sinc(t) * window;
}

/**
 * @brief Interpolates a history at an absolute position.
 *
 * @details
 * The available range of the history bounds the taps, so a point closer
 * than K samples to the oldest or newest sample reads only what exists
 * (attenuated result, but never a read outside the history).
 *
 * @param history   Source of the samples.
 * @param position  Absolute position, in samples.
 * @return The interpolated value.
 */
float windowed_sinc_interpolator::interpolate(const sample_history& history,
                                              double position) const noexcept {
  return interpolate([&history](std::int64_t n) { return history.at(n); },
                     history.begin_index(), history.end_index(), position);
}

/**
 * @brief Interpolates a contiguous array.
 * @param samples   The samples; element i has index i.
 * @param position  Position, in samples.
 * @return The interpolated value.
 */
float windowed_sinc_interpolator::interpolate(std::span<const float> samples,
                                              double position) const noexcept {
  return interpolate(
      [samples](std::int64_t n) {
        return samples[static_cast<std::size_t>(n)];
      },
      0, static_cast<std::int64_t>(samples.size()), position);
}

}  // namespace dsp
