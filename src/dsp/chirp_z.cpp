/* Transformada chirp-z (algoritmo de Bluestein) sobre FFTW.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 1, ver include/dsp/chirp_z.h.
 */

/**
 * @file chirp_z.cpp
 * @brief Implementation of dsp::chirp_z.
 */

#include "dsp/chirp_z.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>
#include <stdexcept>

#include "dsp/fft_size.h"

namespace dsp {

namespace {

using complex_type = chirp_z::complex_type;

/// exp(j 2 pi @p cycles), reduced modulo one cycle in double before the
/// rounding to float.
complex_type unit_phasor(double cycles) {
  const double angle = 2.0 * std::numbers::pi * (cycles - std::floor(cycles));
  return {static_cast<float>(std::cos(angle)),
          static_cast<float>(std::sin(angle))};
}

/// @p n squared, exactly, as a double (n < 2^26 in practice).
double squared(std::size_t n) {
  const auto d = static_cast<double>(n);
  return d * d;
}

std::size_t checked_length(std::size_t input_length, std::size_t points) {
  if (input_length == 0 || points == 0) {
    throw std::invalid_argument("chirp_z: empty input or output");
  }
  return fft_size(input_length + points - 1);
}

complex_type* as_complex(fftwf_complex* p) {
  return reinterpret_cast<complex_type*>(p);
}

}  // namespace

chirp_z::chirp_z(std::size_t input_length, std::size_t points, double start,
                 double step)
    : chirp_in_(input_length),
      chirp_out_(points),
      kernel_(checked_length(input_length, points)),
      work_(kernel_.size()),
      forward_(static_cast<int>(work_.size()), work_.data(), work_.data(),
               FFTW_ESTIMATE),
      inverse_(static_cast<int>(work_.size()), work_.data(), work_.data(),
               FFTW_ESTIMATE) {
  for (std::size_t n = 0; n < input_length; ++n) {
    chirp_in_[n] = unit_phasor(
        -(start * static_cast<double>(n) + 0.5 * step * squared(n)));
  }
  for (std::size_t k = 0; k < points; ++k) {
    chirp_out_[k] = unit_phasor(-0.5 * step * squared(k));
  }

  // B = FFT(b) / L, b[m] = exp(+j pi df m^2) for m = -(N-1) ... M-1, stored
  // circularly: m >= 0 at index m, m < 0 at index L + m.
  const std::size_t length = work_.size();
  complex_type* w = as_complex(work_.data());
  std::fill(w, w + length, complex_type{});
  for (std::size_t m = 0; m < points; ++m) {
    w[m] = unit_phasor(0.5 * step * squared(m));
  }
  for (std::size_t m = 1; m < input_length; ++m) {
    w[length - m] = unit_phasor(0.5 * step * squared(m));
  }
  forward_.execute();
  const float scale = 1.0f / static_cast<float>(length);
  for (std::size_t i = 0; i < length; ++i) {
    kernel_[i] = w[i] * scale;
  }
}

void chirp_z::compute(std::span<const float> x, std::span<complex_type> out) {
  assert(x.size() == chirp_in_.size());
  assert(out.size() == chirp_out_.size());
  const std::size_t length = work_.size();
  complex_type* w = as_complex(work_.data());

  for (std::size_t n = 0; n < chirp_in_.size(); ++n) {
    w[n] = x[n] * chirp_in_[n];
  }
  std::fill(w + chirp_in_.size(), w + length, complex_type{});
  forward_.execute();
  for (std::size_t i = 0; i < length; ++i) {
    w[i] *= kernel_[i];
  }
  inverse_.execute();
  for (std::size_t k = 0; k < chirp_out_.size(); ++k) {
    out[k] = w[k] * chirp_out_[k];
  }
}

}  // namespace dsp
