/* Vista de frecuencia del analizador en la GUI.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/app/frequency_navigation.h.
 *
 * Modificación: ampliar, reducir y desplazar la vista.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28 (M2-07), ver include/app/frequency_navigation.h.
 */

/**
 * @file frequency_navigation.cpp
 * @brief Implementation of the analyzer's frequency navigation.
 */

#include "app/frequency_navigation.h"

#include <algorithm>

namespace app {

namespace {

/// Ends of @p view on the scale of its axis.
struct scale_ends {
  double low;
  double high;
};

scale_ends ends_of(const dsp::frequency_view& view) {
  return {dsp::to_axis_scale(view.low_frequency, view.axis),
          dsp::to_axis_scale(view.high_frequency, view.axis)};
}

/// @p view with ends @p e (on the scale of the axis), made valid.
dsp::frequency_view with_ends(dsp::frequency_view view, scale_ends e,
                              double sample_rate) {
  view.low_frequency = dsp::from_axis_scale(e.low, view.axis);
  view.high_frequency = dsp::from_axis_scale(e.high, view.axis);
  return dsp::sanitize(view, sample_rate);
}

}  // namespace

double frequency_fraction(double f, const dsp::frequency_view& view) {
  const scale_ends e = ends_of(view);
  return (dsp::to_axis_scale(f, view.axis) - e.low) / (e.high - e.low);
}

double frequency_at(double fraction, const dsp::frequency_view& view) {
  const scale_ends e = ends_of(view);
  return dsp::from_axis_scale(e.low + fraction * (e.high - e.low), view.axis);
}

dsp::frequency_view zoom(const dsp::frequency_view& view, double factor,
                         double sample_rate) {
  const dsp::frequency_view valid = dsp::sanitize(view, sample_rate);
  const scale_ends e = ends_of(valid);
  const double centre = 0.5 * (e.low + e.high);
  const double half = 0.5 * (e.high - e.low) * factor;
  // Ends beyond the axis are clamped by sanitize(), but the log of a
  // negative frequency is not defined: keep them on the axis first.
  const double lowest =
      dsp::to_axis_scale(dsp::lowest_frequency(view.axis), view.axis);
  const double highest = dsp::to_axis_scale(sample_rate / 2.0, view.axis);
  return with_ends(
      valid,
      {std::max(centre - half, lowest), std::min(centre + half, highest)},
      sample_rate);
}

dsp::frequency_view pan(const dsp::frequency_view& view, double divisions,
                        double sample_rate) {
  const dsp::frequency_view valid = dsp::sanitize(view, sample_rate);
  const scale_ends e = ends_of(valid);
  const double lowest =
      dsp::to_axis_scale(dsp::lowest_frequency(view.axis), view.axis);
  const double highest = dsp::to_axis_scale(sample_rate / 2.0, view.axis);
  const double shift =
      std::clamp(divisions / FREQUENCY_DIVISIONS * (e.high - e.low),
                 lowest - e.low, highest - e.high);
  return with_ends(valid, {e.low + shift, e.high + shift}, sample_rate);
}

}  // namespace app
