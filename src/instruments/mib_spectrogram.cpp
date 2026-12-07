/* Espectrograma de dos canales del grupo: una columna de magnitud
 * calibrada por cada avance H de ventanas con traslape, sin huecos ni
 * repeticiones, en los puntos del eje de frecuencia lineal o logarítmico.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M4.
 *
 * Modificación: ventanas con traslape y cadencia de las columnas.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #38 (FR-17, NFR-19, NFR-20), ver
 * include/instruments/mib_spectrogram.h.
 *
 * Modificación: magnitud calibrada en los puntos del eje de frecuencia.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #39 (FR-16, FR-18, NFR-17, NFR-18), ver
 * include/instruments/mib_spectrogram.h.
 *
 * Modificación: descripción del encabezado, que todavía decía «esqueleto
 * inicial».
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: el encabezado describía la clase vacía de M0 y no lo que
 * hace el instrumento terminado.
 */

/**
 * @file mib_spectrogram.cpp
 * @brief Implementation of the group's spectrogram.
 */

#include "instruments/mib_spectrogram.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "dsp/analysis_window.h"
#include "dsp/cell_peaks.h"

namespace instruments {

namespace {

/// @brief Samples processed per inner step of push().
inline constexpr std::size_t PROCESS_CHUNK_FRAMES = 1024;

/// @brief Longest window FR-17 lets the user choose, in seconds.
inline constexpr double MAX_USER_WINDOW_SECONDS = 0.5;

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
  rebuild();

  // Reserve for the longest window FR-17 allows, plus the samples of one
  // inner step, so a change of T_w within the range never drops samples.
  const double longest = std::max(MAX_USER_WINDOW_SECONDS,
                                  effective_window(settings_.window_seconds));
  const auto capacity =
      static_cast<std::size_t>(std::ceil(longest * sample_rate_)) +
      PROCESS_CHUNK_FRAMES;
  for (dsp::sample_history& history : history_) {
    history.reserve(capacity);
  }
}

void mib_spectrogram::configure(const spectrogram_settings& settings) {
  settings_ = settings;
  if (sample_rate_ > 0.0) {
    rebuild();
  }
}

void mib_spectrogram::rebuild() {
  if (sample_rate_ <= 0.0) {
    return;
  }
  const double seconds = effective_window(settings_.window_seconds);
  const double length =
      std::max(static_cast<double>(dsp::analysis_window::MIN_LENGTH),
               std::round(seconds * sample_rate_));
  window_length_ = static_cast<std::size_t>(length);
  const double hop =
      std::max(1.0, (1.0 - effective_overlap(settings_.overlap)) *
                        static_cast<double>(window_length_));
  segmenter_.configure(window_length_, hop);

  dsp::frequency_view view;
  view.width = settings_.width;
  view.low_frequency = settings_.low_frequency;
  view.high_frequency = settings_.high_frequency;
  view.axis = settings_.axis;
  grid_.emplace(view, sample_rate_);
  estimator_.emplace(*grid_, window_length_);
  window_.resize(window_length_);
  fine_.resize(estimator_->plan().size());
  cells_.resize(grid_->size());
}

void mib_spectrogram::push(std::span<const float> a, std::span<const float> b) {
  assert(a.size() == b.size());
  const std::size_t count = a.size();
  for (std::size_t offset = 0; offset < count;) {
    const std::size_t frames = std::min(count - offset, PROCESS_CHUNK_FRAMES);
    history_[index(channel::a)].push(a.subspan(offset, frames));
    history_[index(channel::b)].push(b.subspan(offset, frames));
    received_ += static_cast<std::int64_t>(frames);

    windows_.clear();
    segmenter_.consume(received_, windows_);
    for (const dsp::spectrogram_segmenter::window& window : windows_) {
      spectrogram_column column;
      column.time = window.center;
      compute_column(window, column);
      pending_.push_back(std::move(column));
    }
    offset += frames;
  }
}

void mib_spectrogram::compute_column(
    const dsp::spectrogram_segmenter::window& window,
    spectrogram_column& column) {
  if (!estimator_) {
    return;
  }
  for (std::size_t ch = 0; ch < CHANNEL_COUNT; ++ch) {
    if (!settings_.visible[ch]) {
      continue;
    }
    const bool copied =
        history_[ch].copy(window.first, std::span<float>(window_));
    // prepare() reserved the history for the longest window FR-17 allows.
    assert(copied);
    estimator_->compute(window_, fine_);
    dsp::cell_peaks(fine_, estimator_->plan().cell_offsets(), cells_);

    std::vector<float>& magnitudes = column.magnitudes[ch];
    magnitudes.resize(cells_.size());
    for (std::size_t k = 0; k < cells_.size(); ++k) {
      magnitudes[k] = std::abs(cells_[k]);
    }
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
  return dsp::analysis_window::resolution_of(window_seconds);
}

double mib_spectrogram::window_of(double resolution_hz) const {
  return dsp::analysis_window::duration_for(resolution_hz);
}

}  // namespace instruments
