/* Analizador de espectro de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M2 y M3.
 *
 * Modificación: producción de cuadros de X, Y y ambos.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26 (M2-05), ver include/instruments/mib_spectrum_analyzer.h.
 *
 * Modificación: la vista de los ajustes con dsp::view_of().
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28: la GUI y el instrumento la toman con la misma función
 * (DRY).
 */

/**
 * @file mib_spectrum_analyzer.cpp
 * @brief Implementation of the group's spectrum analyzer.
 */

#include "instruments/mib_spectrum_analyzer.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <stdexcept>

#include "dsp/cell_peaks.h"

namespace instruments {

namespace {

using index_type = dsp::sample_history::index_type;
using dsp::view_of;

}  // namespace

void mib_spectrum_analyzer::prepare(double sample_rate) {
  if (!std::isfinite(sample_rate) || sample_rate <= 0.0) {
    throw std::invalid_argument("mib_spectrum_analyzer: invalid sample rate");
  }
  sample_rate_ = sample_rate;
  for (auto& history : history_) {
    // Also empties it and restarts the indices at 0.
    history.reserve(spectrum_analyzer_policy::history_length(sample_rate));
  }
  rebuild();
  last_end_.reset();
  dirty_ = true;
}

void mib_spectrum_analyzer::configure(const spectrum_settings& settings) {
  const bool new_view = view_of(settings) != view_of(settings_);
  settings_ = settings;
  if (sample_rate_ > 0.0 && (new_view || !estimator_)) {
    rebuild();
  }
  // The next render() hands over a frame with these settings at once.
  dirty_ = true;
}

void mib_spectrum_analyzer::push(std::span<const float> a,
                                 std::span<const float> b) {
  history_[CHANNEL_A].push(a);
  history_[CHANNEL_B].push(b);
}

bool mib_spectrum_analyzer::render(spectrum_frame& frame) {
  // H needs milestone M3 (FR-11); until then it gives no frame.
  if (!estimator_ || settings_.quantity == spectrum_quantity::response) {
    return false;
  }
  // Newest multiple of the hop: frames do not depend on how the samples
  // were split into push() calls.
  const auto hop = static_cast<index_type>(timing_.hop_length);
  const index_type end = history_[CHANNEL_A].end_index() / hop * hop;
  if (end == 0) {
    return false;  // not one hop of signal yet
  }
  if (!dirty_ && last_end_ && end <= *last_end_) {
    return false;  // the same frame as the last one handed over
  }

  switch (settings_.quantity) {
    case spectrum_quantity::input:
      compute_channel(CHANNEL_A, end, frame.points);
      frame.output_points.clear();
      break;
    case spectrum_quantity::output:
      compute_channel(CHANNEL_B, end, frame.points);
      frame.output_points.clear();
      break;
    case spectrum_quantity::both:
      compute_channel(CHANNEL_A, end, frame.points);
      compute_channel(CHANNEL_B, end, frame.output_points);
      break;
    case spectrum_quantity::response:
      return false;  // handled above
  }
  // No trigger until milestone M3, so the phases mean nothing (FR-14).
  frame.phase_valid = false;
  frame.triggered = false;
  last_end_ = end;
  dirty_ = false;
  return true;
}

void mib_spectrum_analyzer::rearm() {}

void mib_spectrum_analyzer::rebuild() {
  grid_.emplace(view_of(settings_), sample_rate_);
  timing_ = spectrum_analyzer_policy::timing_for(*grid_);
  estimator_.emplace(*grid_, timing_.window_length);
  window_.resize(timing_.window_length);
  fine_.resize(estimator_->plan().size());
  cells_.resize(grid_->size());
}

void mib_spectrum_analyzer::compute_channel(
    std::size_t channel, index_type end, std::vector<spectrum_point>& points) {
  const dsp::sample_history& history = history_[channel];
  const auto n = static_cast<index_type>(window_.size());
  const index_type first = end - n;
  // Samples before the first one pushed count as zero (#26, decision 3):
  // frames come from the first hop on, as in the study of NFR-15.
  const auto zeros = static_cast<std::size_t>(std::max<index_type>(-first, 0));
  std::fill_n(window_.begin(), zeros, 0.0F);
  [[maybe_unused]] const bool copied = history.copy(
      std::max<index_type>(first, 0), std::span<float>(window_).subspan(zeros));
  // history_length() keeps the window of any view up to one hop back.
  assert(copied);

  estimator_->compute(window_, fine_);
  dsp::cell_peaks(fine_, estimator_->plan().cell_offsets(), cells_);

  const auto frequencies = grid_->points();
  points.resize(cells_.size());
  for (std::size_t k = 0; k < cells_.size(); ++k) {
    points[k] = {frequencies[k], std::abs(cells_[k]), 0.0F};
  }
}

}  // namespace instruments
