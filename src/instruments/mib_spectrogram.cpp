/* Espectrograma de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M4.
 *
 * Modificación: ventanas con traslape y cadencia de las columnas.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: el grupo (EL5805)
 * Razón guía: #38 (FR-17, NFR-19, NFR-20), ver
 * include/instruments/mib_spectrogram.h.
 */

/**
 * @file mib_spectrogram.cpp
 * @brief Implementation of the group's spectrogram.
 */

#include "instruments/mib_spectrogram.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "dsp/analysis_window.h"

namespace instruments {

namespace {

/// @brief T_w to use: the requested one, or the default if invalid.
double effective_window(double window_seconds) {
  if (!std::isfinite(window_seconds) || window_seconds <= 0.0) {
    return spectrogram_settings{}.window_seconds;
  }
  return window_seconds;
}

/// @brief o to use, clamped to the range FR-17 allows.
double effective_overlap(double overlap) {
  if (!std::isfinite(overlap)) {
    return 0.0;
  }
  return std::clamp(overlap, 0.0, 0.9);
}

}  // namespace

void mib_spectrogram::prepare(double sample_rate) {
  if (!std::isfinite(sample_rate) || sample_rate <= 0.0) {
    throw std::invalid_argument("mib_spectrogram: invalid sample rate");
  }
  sample_rate_ = sample_rate;
  received_ = 0;
  windows_.clear();
  pending_.clear();
  segmenter_.prepare(sample_rate);
  refresh_timing();
}

void mib_spectrogram::configure(const spectrogram_settings& settings) {
  settings_ = settings;
  refresh_timing();
}

void mib_spectrogram::refresh_timing() {
  if (sample_rate_ <= 0.0) {
    return;
  }
  const double seconds = effective_window(settings_.window_seconds);
  const double length =
      std::max(static_cast<double>(dsp::analysis_window::MIN_LENGTH),
               std::round(seconds * sample_rate_));
  const auto window_length = static_cast<std::size_t>(length);
  const double hop =
      std::max(1.0, (1.0 - effective_overlap(settings_.overlap)) *
                        static_cast<double>(window_length));
  segmenter_.configure(window_length, hop);
}

void mib_spectrogram::push(std::span<const float> a,
                           std::span<const float> /*b*/) {
  received_ += static_cast<std::int64_t>(a.size());
  windows_.clear();
  segmenter_.consume(received_, windows_);
  for (const dsp::spectrogram_segmenter::window& window : windows_) {
    spectrogram_column column;
    column.time = window.center;
    pending_.push_back(std::move(column));
  }
}

std::size_t mib_spectrogram::render(std::vector<spectrogram_column>& columns) {
  columns.clear();
  columns.insert(columns.end(), std::make_move_iterator(pending_.begin()),
                 std::make_move_iterator(pending_.end()));
  pending_.clear();
  return columns.size();
}

double mib_spectrogram::resolution_of(double window_seconds) const {
  return 1.0 / window_seconds;
}

double mib_spectrogram::window_of(double resolution_hz) const {
  return 1.0 / resolution_hz;
}

}  // namespace instruments
