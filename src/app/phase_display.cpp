/* Reglas de despliegue de la fase y de las unidades de magnitud.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04), ver include/app/phase_display.h.
 *
 * Modificación: blanqueo relativo al pico de cada curva.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: ver include/app/phase_display.h.
 */

/**
 * @file phase_display.cpp
 * @brief Implementation of app::phase_display.
 */

#include "app/phase_display.h"

#include <algorithm>
#include <cmath>

namespace app {

namespace {

/// Largest jump between consecutive phases that is still a real change.
constexpr double MAX_PHASE_STEP_DEGREES = 180.0;

/// Whether the phase of a point of magnitude @p m is worth drawing, with
/// @p floor the smallest magnitude inside the range below the peak.
bool visible(double m, const magnitude_scale& scale, double floor) {
  return m > 0.0 && m >= floor && magnitude_fraction(m, scale) >= 0.0;
}

/// Largest magnitude of @p points (0 if empty).
double peak_of(std::span<const instruments::spectrum_point> points) {
  double peak = 0.0;
  for (const auto& p : points) {
    peak = std::max(peak, static_cast<double>(p.magnitude));
  }
  return peak;
}

}  // namespace

double phase_fraction(double degrees) {
  return std::clamp((degrees + 180.0) / 360.0, 0.0, 1.0);
}

bool phase_shown(const instruments::spectrum_frame* frame,
                 instruments::spectrum_quantity quantity) {
  if (frame == nullptr) {
    return false;
  }
  return quantity == instruments::spectrum_quantity::response ||
         frame->phase_valid;
}

void phase_runs(std::span<const instruments::spectrum_point> points,
                const magnitude_scale& scale, double range_db,
                std::vector<phase_run>& runs) {
  runs.clear();
  const double floor = peak_of(points) * std::pow(10.0, -range_db / 20.0);
  bool open = false;
  for (std::size_t k = 0; k < points.size(); ++k) {
    if (!visible(points[k].magnitude, scale, floor)) {
      open = false;
      continue;
    }
    const bool wraps =
        open && std::abs(static_cast<double>(points[k].phase) -
                         static_cast<double>(points[k - 1].phase)) >
                    MAX_PHASE_STEP_DEGREES;
    if (!open || wraps) {
      runs.push_back({k, k});
      open = true;
    }
    runs.back().last = k + 1;
  }
}

std::string_view magnitude_unit(bool decibels,
                                instruments::spectrum_quantity quantity) {
  if (quantity == instruments::spectrum_quantity::response) {
    return decibels ? "dB" : "×";
  }
  return decibels ? "dBFS" : "FS";
}

}  // namespace app
