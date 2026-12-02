/* Eje de frecuencia de los instrumentos: puntos, celdas y separación local.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-02 (#23), ver include/dsp/frequency_grid.h.
 *
 * Modificación: calcular puntos y bordes en la coordenada de la escala
 * (f o ln f) en lugar de una rama por tipo de eje.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: eliminar lógica duplicada entre eje lineal y logarítmico
 * (DRY) y dejar la diferencia entre ejes en un solo lugar.
 *
 * Modificación: exponer el límite inferior y la coordenada de la escala.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28: la GUI dibuja y navega la vista con la misma
 * coordenada y los mismos límites que la rejilla (SSOT).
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

// DESIGN LORE: The only difference between both axes is the coordinate in
// which they are uniform: f on a linear axis, ln f on a logarithmic one.
// In that coordinate the points are equally spaced and every cell edge is
// the arithmetic midpoint of its neighbours, for both axes; mapped back to
// hertz, the midpoint is arithmetic on a linear axis and geometric on a
// logarithmic one.  Keeping the difference in these two functions avoids
// one branch per axis in every computation.

/// Coordinate of @p f on the scale of the axis.
double to_scale(double f, bool logarithmic) {
  return logarithmic ? std::log(f) : f;
}

/// Frequency of the coordinate @p s on the scale of the axis.
double from_scale(double s, bool logarithmic) {
  return logarithmic ? std::exp(s) : s;
}

}  // namespace

frequency_view view_of(const instruments::spectrum_settings& settings) {
  return {settings.width, settings.low_frequency, settings.high_frequency,
          settings.axis};
}

double lowest_frequency(instruments::frequency_axis axis) {
  return floor_of(frequency_view{.axis = axis});
}

double to_axis_scale(double f, instruments::frequency_axis axis) {
  return to_scale(f, axis == instruments::frequency_axis::logarithmic);
}

double from_axis_scale(double s, instruments::frequency_axis axis) {
  return from_scale(s, axis == instruments::frequency_axis::logarithmic);
}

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
  const bool logarithmic = is_log(view_);
  const double s1 = to_scale(view_.low_frequency, logarithmic);
  const double s2 = to_scale(view_.high_frequency, logarithmic);
  const double step = (s2 - s1) / static_cast<double>(p - 1);
  // Frequency at (possibly fractional) index k of the axis.
  const auto at = [&](double k) {
    return from_scale(s1 + step * k, logarithmic);
  };

  // Points: uniform on the scale of the axis, both ends exact.
  points_.resize(p);
  for (std::size_t k = 0; k < p; ++k) {
    points_[k] = at(static_cast<double>(k));
  }
  points_.front() = view_.low_frequency;
  points_.back() = view_.high_frequency;

  // Cell edges: halfway between neighbouring points on the scale of the
  // axis; the outer ones half a step beyond the ends, clipped to
  // [0, F_s/2].
  edges_.resize(p + 1);
  for (std::size_t k = 0; k <= p; ++k) {
    edges_[k] = at(static_cast<double>(k) - 0.5);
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
