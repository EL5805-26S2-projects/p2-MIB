/* Escala vertical del analizador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/app/magnitude_scale.h.
 */

/**
 * @file magnitude_scale.cpp
 * @brief Implementation of the analyzer's vertical scale.
 */

#include "app/magnitude_scale.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace app {

namespace {

double decibels(double magnitude) {
  return 20.0 * std::log10(magnitude);
}

/// First value of @p scales not below @p v, or the last one.
double first_not_below(const dsp::scale_sequence& scales, double v) {
  for (const double s : scales.values()) {
    if (s >= v) {
      return s;
    }
  }
  return scales.back();
}

}  // namespace

const dsp::scale_sequence& db_scales() {
  static const dsp::scale_sequence scales(MIN_DB_PER_DIVISION,
                                          MAX_DB_PER_DIVISION);
  return scales;
}

const dsp::scale_sequence& linear_tops() {
  static const dsp::scale_sequence scales(1e-6, 10.0);
  return scales;
}

double magnitude_fraction(double magnitude, const magnitude_scale& scale) {
  if (!scale.decibels) {
    return magnitude / scale.linear_top;
  }
  if (magnitude <= 0.0) {
    return -1.0;
  }
  const double range = SPECTRUM_DIVISIONS * scale.db_per_division;
  return (decibels(magnitude) - (scale.reference_db - range)) / range;
}

magnitude_scale autoscale(const magnitude_scale& current,
                          const instruments::spectrum_frame& frame) {
  std::vector<float> m;
  m.reserve(frame.points.size() + frame.output_points.size());
  for (const auto* points : {&frame.points, &frame.output_points}) {
    for (const auto& p : *points) {
      m.push_back(p.magnitude);
    }
  }
  if (m.empty()) {
    return current;
  }
  const double peak = *std::max_element(m.begin(), m.end());
  if (!(peak > 0.0)) {
    return current;
  }

  magnitude_scale out = current;
  if (!current.decibels) {
    out.linear_top = first_not_below(linear_tops(), peak);
    return out;
  }
  out.reference_db =
      (std::floor(decibels(peak) / AUTOSCALE_REFERENCE_STEP_DB) + 1.0) *
      AUTOSCALE_REFERENCE_STEP_DB;
  const auto middle = m.begin() + static_cast<std::ptrdiff_t>(m.size() / 2);
  std::nth_element(m.begin(), middle, m.end());
  const double floor_db =
      *middle > 0.0F
          ? decibels(*middle)
          : out.reference_db - SPECTRUM_DIVISIONS * MAX_DB_PER_DIVISION;
  out.db_per_division = first_not_below(
      db_scales(), (out.reference_db - floor_db) / SPECTRUM_DIVISIONS);
  return out;
}

}  // namespace app
