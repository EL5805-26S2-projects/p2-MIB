/* Ventana de análisis Blackman con su calibración de amplitud.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-03 (#24), ver include/dsp/analysis_window.h.
 */

/**
 * @file analysis_window.cpp
 * @brief Implementation of dsp::analysis_window.
 */

#include "dsp/analysis_window.h"

#include <cassert>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace dsp {

analysis_window::analysis_window(std::size_t length) {
  if (length < MIN_LENGTH) {
    throw std::invalid_argument("analysis_window: fewer than 3 samples");
  }
  coefficients_.resize(length);
  const double step = 2.0 * std::numbers::pi / static_cast<double>(length - 1);
  double sum = 0.0;
  for (std::size_t n = 0; n < length; ++n) {
    const double x = step * static_cast<double>(n);
    const double w = 0.42 - 0.5 * std::cos(x) + 0.08 * std::cos(2.0 * x);
    coefficients_[n] = static_cast<float>(w);
    // The calibration must match the coefficients actually applied.
    sum += static_cast<double>(coefficients_[n]);
  }
  coherent_sum_ = sum;
  amplitude_scale_ = 2.0 / sum;
}

void analysis_window::apply(std::span<const float> in,
                            std::span<float> out) const {
  assert(in.size() == coefficients_.size());
  assert(out.size() == coefficients_.size());
  for (std::size_t n = 0; n < coefficients_.size(); ++n) {
    out[n] = in[n] * coefficients_[n];
  }
}

}  // namespace dsp
