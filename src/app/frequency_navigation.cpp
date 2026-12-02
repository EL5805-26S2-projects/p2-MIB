/* Vista de frecuencia del analizador en la GUI.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/app/frequency_navigation.h.
 */

/**
 * @file frequency_navigation.cpp
 * @brief Implementation of the analyzer's frequency axis.
 */

#include "app/frequency_navigation.h"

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

}  // namespace

double frequency_fraction(double f, const dsp::frequency_view& view) {
  const scale_ends e = ends_of(view);
  return (dsp::to_axis_scale(f, view.axis) - e.low) / (e.high - e.low);
}

double frequency_at(double fraction, const dsp::frequency_view& view) {
  const scale_ends e = ends_of(view);
  return dsp::from_axis_scale(e.low + fraction * (e.high - e.low), view.axis);
}

}  // namespace app
