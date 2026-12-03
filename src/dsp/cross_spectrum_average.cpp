/* Promedio de los espectros cruzado y de potencia de dos canales.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03), ver include/dsp/cross_spectrum_average.h.
 */

/**
 * @file cross_spectrum_average.cpp
 * @brief Implementation of dsp::cross_spectrum_average.
 */

#include "dsp/cross_spectrum_average.h"

#include <algorithm>
#include <cassert>

namespace dsp {

void cross_spectrum_average::resize(std::size_t points, double memory) {
  sxy_.assign(points, {});
  sxx_.assign(points, 0.0);
  min_weight_ = 1.0 / std::max(memory, 1.0);
  count_ = 0;
}

void cross_spectrum_average::reset() noexcept {
  std::ranges::fill(sxy_, std::complex<double>{});
  std::ranges::fill(sxx_, 0.0);
  count_ = 0;
}

void cross_spectrum_average::add(
    std::span<const std::complex<float>> x,
    std::span<const std::complex<float>> y) noexcept {
  assert(x.size() == size() && y.size() == size());
  ++count_;
  const double weight =
      std::max(1.0 / static_cast<double>(count_), min_weight_);
  const double keep = 1.0 - weight;
  for (std::size_t i = 0; i < size(); ++i) {
    const std::complex<double> xi(x[i]);
    const std::complex<double> yi(y[i]);
    sxy_[i] = (keep * sxy_[i]) + (weight * std::conj(xi) * yi);
    sxx_[i] = (keep * sxx_[i]) + (weight * std::norm(xi));
  }
}

void cross_spectrum_average::response(
    std::span<std::complex<float>> h) const noexcept {
  assert(h.size() == size());
  const double peak = sxx_.empty() ? 0.0 : std::ranges::max(sxx_);
  const double floor = MIN_INPUT_RATIO * peak;
  for (std::size_t i = 0; i < size(); ++i) {
    h[i] = sxx_[i] > floor && sxx_[i] > 0.0
               ? std::complex<float>(sxy_[i] / sxx_[i])
               : std::complex<float>{};
  }
}

}  // namespace dsp
