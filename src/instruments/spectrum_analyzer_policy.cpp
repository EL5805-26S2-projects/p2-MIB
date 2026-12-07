/* Política de tiempo del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 2, ver include/instruments/spectrum_analyzer_policy.h.
 *
 * Modificación: largo del historial que necesita el analizador.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26, decisión 1: el historial se dimensiona con las mismas
 * reglas de redondeo que la ventana y el avance (SSOT).
 *
 * Modificación: ventana y avance de la respuesta H.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03), ver include/instruments/spectrum_analyzer_policy.h.
 */

/**
 * @file spectrum_analyzer_policy.cpp
 * @brief Implementation of instruments::spectrum_analyzer_policy.
 */

#include "instruments/spectrum_analyzer_policy.h"

#include <algorithm>
#include <cmath>

#include "dsp/analysis_window.h"

namespace instruments::spectrum_analyzer_policy {

namespace {

/// Samples of a window of @p seconds at @p fs: round(seconds fs), at least
/// dsp::analysis_window::MIN_LENGTH.
std::size_t window_samples(double seconds, double fs) {
  return std::max(static_cast<std::size_t>(std::llround(seconds * fs)),
                  dsp::analysis_window::MIN_LENGTH);
}

/// Samples of a hop of @p seconds at @p fs: round(seconds fs), at least 1.
std::size_t hop_samples(double seconds, double fs) {
  return std::max(static_cast<std::size_t>(std::llround(seconds * fs)),
                  std::size_t{1});
}

/// Window duration for a resolution target @p resolution, in s.
double window_seconds_for(double resolution) {
  return std::max(dsp::analysis_window::duration_for(resolution),
                  MIN_WINDOW_SECONDS);
}

/// Timing of a window of @p seconds at @p fs, with its hop.
timing timing_of(double resolution, double seconds, double fs) {
  timing t{};
  t.resolution = resolution;
  t.window_length = window_samples(seconds, fs);
  t.window_seconds = static_cast<double>(t.window_length) / fs;
  t.hop_length = hop_samples(
      std::min(MAX_HOP_SECONDS, t.window_seconds / HOPS_PER_WINDOW), fs);
  t.hop_seconds = static_cast<double>(t.hop_length) / fs;
  return t;
}

}  // namespace

timing timing_for(const dsp::frequency_grid& grid) {
  const double resolution =
      std::max(SPACINGS_PER_RESOLUTION * grid.min_spacing(), MIN_RESOLUTION_HZ);
  return timing_of(resolution, window_seconds_for(resolution),
                   grid.sample_rate());
}

timing response_timing_for(const dsp::frequency_grid& grid) {
  const timing view = timing_for(grid);
  return timing_of(view.resolution,
                   std::max(view.window_seconds, MIN_RESPONSE_WINDOW_SECONDS),
                   grid.sample_rate());
}

std::size_t history_length(double sample_rate) {
  // The finest resolution gives the longest window.
  return window_samples(window_seconds_for(MIN_RESOLUTION_HZ), sample_rate) +
         hop_samples(MAX_HOP_SECONDS, sample_rate);
}

}  // namespace instruments::spectrum_analyzer_policy
