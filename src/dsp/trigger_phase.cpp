/* Fase de cada punto de la vista referida al instante de disparo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02), ver include/dsp/trigger_phase.h.
 *
 * Modificación: frecuencia refinada desde el máximo local del lóbulo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: ver include/dsp/trigger_phase.h.
 */

/**
 * @file trigger_phase.cpp
 * @brief Implementation of the phase at the trigger instant.
 */

#include "dsp/trigger_phase.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>

namespace dsp {

double refined_frequency(std::span<const std::complex<float>> values,
                         std::span<const double> frequencies, std::size_t i) {
  assert(values.size() == frequencies.size());
  assert(i < values.size());
  if (i == 0 || i + 1 >= values.size()) {
    return frequencies[i];
  }
  const float m0 = std::abs(values[i - 1]);
  const float m1 = std::abs(values[i]);
  const float m2 = std::abs(values[i + 1]);
  if (m0 <= 0.0F || m1 <= 0.0F || m2 <= 0.0F) {
    return frequencies[i];
  }
  // Newton form of the parabola through (x0, y0), (x1, y1), (x2, y2):
  // y = y0 + d0 (x - x0) + a (x - x0)(x - x1), vertex where y' = 0.
  const double x0 = frequencies[i - 1];
  const double x1 = frequencies[i];
  const double x2 = frequencies[i + 1];
  const double d0 = (std::log(m1) - std::log(m0)) / (x1 - x0);
  const double d1 = (std::log(m2) - std::log(m1)) / (x2 - x1);
  const double a = (d1 - d0) / (x2 - x0);
  if (!(a < 0.0)) {
    return x1;
  }
  return std::clamp((0.5 * (x0 + x1)) - (d0 / (2.0 * a)), x0, x2);
}

std::size_t local_peak(std::span<const std::complex<float>> values,
                       std::size_t i) noexcept {
  assert(i < values.size());
  for (;;) {
    std::size_t best = i;
    if (i > 0 && std::norm(values[i - 1]) > std::norm(values[best])) {
      best = i - 1;
    }
    if (i + 1 < values.size() &&
        std::norm(values[i + 1]) > std::norm(values[best])) {
      best = i + 1;
    }
    if (best == i) {
      return i;
    }
    i = best;
  }
}

double wrap_degrees(double degrees) {
  double wrapped = std::remainder(degrees, 360.0);  // in [-180, 180]
  if (wrapped <= -180.0) {
    wrapped += 360.0;
  }
  return wrapped;
}

void trigger_phases(std::span<const std::complex<float>> values,
                    std::span<const double> frequencies,
                    std::span<const std::size_t> peaks,
                    const phase_reference& reference, std::span<float> phases) {
  assert(phases.size() == peaks.size());
  assert(values.size() == frequencies.size());
  const double to_omega = 2.0 * std::numbers::pi / reference.sample_rate;
  const double centre = 0.5 * static_cast<double>(reference.window_length - 1);
  const double centre_to_trigger = centre - reference.trigger_offset;
  for (std::size_t k = 0; k < peaks.size(); ++k) {
    const std::size_t i = peaks[k];
    assert(i < values.size());
    const double at_centre = std::arg(std::complex<double>(values[i])) +
                             (to_omega * frequencies[i] * centre);
    const double omega = to_omega * refined_frequency(values, frequencies,
                                                      local_peak(values, i));
    const double radians = at_centre - (omega * centre_to_trigger);
    phases[k] =
        static_cast<float>(wrap_degrees(radians * 180.0 / std::numbers::pi));
  }
}

}  // namespace dsp
