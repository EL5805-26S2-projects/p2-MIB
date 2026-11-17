/* Política de tiempo del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 2, ver include/instruments/spectrum_analyzer_policy.h.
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

timing timing_for(const dsp::frequency_grid& grid) {
  const double fs = grid.sample_rate();
  timing t{};
  t.resolution =
      std::max(SPACINGS_PER_RESOLUTION * grid.min_spacing(), MIN_RESOLUTION_HZ);
  const double seconds = std::max(
      dsp::analysis_window::duration_for(t.resolution), MIN_WINDOW_SECONDS);
  t.window_length =
      std::max(static_cast<std::size_t>(std::llround(seconds * fs)),
               dsp::analysis_window::MIN_LENGTH);
  t.window_seconds = static_cast<double>(t.window_length) / fs;
  const double hop =
      std::min(MAX_HOP_SECONDS, t.window_seconds / HOPS_PER_WINDOW);
  t.hop_length = std::max(static_cast<std::size_t>(std::llround(hop * fs)),
                          std::size_t{1});
  t.hop_seconds = static_cast<double>(t.hop_length) / fs;
  return t;
}

}  // namespace instruments::spectrum_analyzer_policy
