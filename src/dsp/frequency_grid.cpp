/* Eje de frecuencia de los instrumentos: puntos, celdas y separación local.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-02 (#23), ver include/dsp/frequency_grid.h.
 */

/**
 * @file frequency_grid.cpp
 * @brief Implementation of dsp::frequency_grid and dsp::sanitize().
 */

#include "dsp/frequency_grid.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dsp {

namespace {

bool is_log(const frequency_view& view) {
  return view.axis == instruments::frequency_axis::logarithmic;
}

/// Lowest frequency a view with this axis may reach.
double floor_of(const frequency_view& view) {
  return is_log(view) ? MIN_LOG_FREQUENCY_HZ : 0.0;
}

}  // namespace

frequency_view sanitize(const frequency_view& view, double sample_rate) {
  const double nyquist = sample_rate / 2.0;
  const double lowest = floor_of(view);
  if (!std::isfinite(sample_rate) || nyquist - lowest < MIN_VIEW_SPAN_HZ) {
    throw std::invalid_argument("frequency_grid: invalid sample rate");
  }

  frequency_view out = view;
  out.width = std::max(view.width, MIN_VIEW_WIDTH);

  const instruments::spectrum_settings defaults{};
  double low = std::isfinite(view.low_frequency) ? view.low_frequency
                                                 : defaults.low_frequency;
  double high = std::isfinite(view.high_frequency) ? view.high_frequency
                                                   : defaults.high_frequency;
  low = std::clamp(low, lowest, nyquist);
  high = std::clamp(high, lowest, nyquist);

  if (high - low < MIN_VIEW_SPAN_HZ) {
    const double centre = 0.5 * (low + high);
    low = centre - 0.5 * MIN_VIEW_SPAN_HZ;
    high = centre + 0.5 * MIN_VIEW_SPAN_HZ;
    if (low < lowest) {
      high += lowest - low;
      low = lowest;
    }
    if (high > nyquist) {
      low -= high - nyquist;
      high = nyquist;
    }
  }

  out.low_frequency = low;
  out.high_frequency = high;
  return out;
}

frequency_grid::frequency_grid(const frequency_view& view, double sample_rate)
    : view_(sanitize(view, sample_rate)), sample_rate_(sample_rate) {
  const std::size_t p = view_.width;
  const double f1 = view_.low_frequency;
  const double f2 = view_.high_frequency;
  const double last = static_cast<double>(p - 1);

  // Points: uniform on the scale of the axis, both ends exact.
  points_.resize(p);
  if (is_log(view_)) {
    const double log1 = std::log(f1);
    const double step = (std::log(f2) - log1) / last;
    for (std::size_t k = 0; k < p; ++k) {
      points_[k] = std::exp(log1 + step * static_cast<double>(k));
    }
  } else {
    for (std::size_t k = 0; k < p; ++k) {
      points_[k] = f1 + (f2 - f1) * (static_cast<double>(k) / last);
    }
  }
  points_.front() = f1;
  points_.back() = f2;

  // Cell edges: midpoints on the scale of the axis; the outer edges half a
  // step beyond the ends, clipped to [0, F_s/2].
  edges_.resize(p + 1);
  if (is_log(view_)) {
    for (std::size_t k = 1; k < p; ++k) {
      edges_[k] = std::sqrt(points_[k - 1] * points_[k]);
    }
    const double half_ratio = std::sqrt(points_[1] / points_[0]);
    edges_.front() = points_.front() / half_ratio;
    edges_.back() = points_.back() * half_ratio;
  } else {
    for (std::size_t k = 1; k < p; ++k) {
      edges_[k] = 0.5 * (points_[k - 1] + points_[k]);
    }
    const double half_step = 0.5 * (points_[1] - points_[0]);
    edges_.front() = points_.front() - half_step;
    edges_.back() = points_.back() + half_step;
  }
  edges_.front() = std::max(edges_.front(), 0.0);
  edges_.back() = std::min(edges_.back(), sample_rate_ / 2.0);

  // Local spacing: half the distance between both neighbours, or the
  // distance to the only neighbour at the ends.
  spacing_.resize(p);
  spacing_.front() = points_[1] - points_[0];
  spacing_.back() = points_[p - 1] - points_[p - 2];
  for (std::size_t k = 1; k + 1 < p; ++k) {
    spacing_[k] = 0.5 * (points_[k + 1] - points_[k - 1]);
  }
  min_spacing_ = *std::min_element(spacing_.begin(), spacing_.end());
}

}  // namespace dsp
