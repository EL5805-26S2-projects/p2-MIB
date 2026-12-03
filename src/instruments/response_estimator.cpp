/* Estimación de la respuesta en frecuencia H de la ruta.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03), ver include/instruments/response_estimator.h.
 *
 * Modificación: ventanas posteriores a un instante y promedio asentado.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #36 (M3-06), ver include/instruments/response_estimator.h.
 */

/**
 * @file response_estimator.cpp
 * @brief Implementation of instruments::response_estimator.
 */

#include "instruments/response_estimator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "dsp/trigger_phase.h"

namespace instruments {

namespace {

/// For each point k of @p grid, the fine point of its cell nearest to its
/// frequency.
void nearest_fine_points(const dsp::frequency_grid& grid,
                         const dsp::evaluation_plan& plan,
                         std::vector<std::size_t>& nearest) {
  const auto points = grid.points();
  const auto fine = plan.frequencies();
  const auto offsets = plan.cell_offsets();
  nearest.resize(points.size());
  for (std::size_t k = 0; k < points.size(); ++k) {
    std::size_t best = offsets[k];
    for (std::size_t i = offsets[k] + 1; i < offsets[k + 1]; ++i) {
      if (std::abs(fine[i] - points[k]) < std::abs(fine[best] - points[k])) {
        best = i;
      }
    }
    nearest[k] = best;
  }
}

/// Smallest multiple of @p step at or above @p value (value >= 0).
response_estimator::index_type round_up(response_estimator::index_type value,
                                        response_estimator::index_type step) {
  return (value + step - 1) / step * step;
}

}  // namespace

void response_estimator::rebuild(const dsp::frequency_grid& grid) {
  timing_ = spectrum_analyzer_policy::response_timing_for(grid);
  estimator_.emplace(grid, timing_.window_length);
  window_a_.resize(timing_.window_length);
  window_b_.resize(timing_.window_length);
  const std::size_t fine = estimator_->plan().size();
  x_.resize(fine);
  y_.resize(fine);
  h_.resize(fine);
  nearest_fine_points(grid, estimator_->plan(), nearest_);
  const double memory =
      spectrum_analyzer_policy::RESPONSE_MEMORY_SECONDS / timing_.hop_seconds;
  average_.resize(fine, memory);
  memory_windows_ = static_cast<std::size_t>(std::ceil(memory));
  last_end_.reset();
}

void response_estimator::reset() noexcept {
  average_.reset();
  last_end_.reset();
}

/**
 * @details
 * Windows end at multiples of the hop, as the frames of X and Y, so the
 * same signal gives the same average however it was pushed.  The first
 * one considered is the oldest whose samples are all in the history; if
 * render() was not called for longer than the history, the windows in
 * between are lost and the average simply continues with the next ones.
 */
std::size_t response_estimator::catch_up(const dsp::sample_history& a,
                                         const dsp::sample_history& b,
                                         index_type end, index_type first) {
  if (!estimator_) {
    return 0;
  }
  const auto n = static_cast<index_type>(timing_.window_length);
  const auto hop = static_cast<index_type>(timing_.hop_length);
  index_type next =
      round_up(std::max({a.begin_index(), b.begin_index(), first}) + n, hop);
  if (last_end_) {
    next = std::max(next, *last_end_ + hop);
  }
  std::size_t added = 0;
  for (; next <= end; next += hop) {
    if (add_window(a, b, next)) {
      ++added;
    }
    last_end_ = next;
  }
  return added;
}

bool response_estimator::add_window(const dsp::sample_history& a,
                                    const dsp::sample_history& b,
                                    index_type end) {
  if (!estimator_) {
    return false;
  }
  const index_type first = end - static_cast<index_type>(window_a_.size());
  if (first < 0 || !a.copy(first, window_a_) || !b.copy(first, window_b_)) {
    return false;
  }
  estimator_->compute(window_a_, x_);
  estimator_->compute(window_b_, y_);
  average_.add(x_, y_);
  return true;
}

void response_estimator::fill(std::span<const double> frequencies,
                              std::vector<spectrum_point>& points) {
  if (!estimator_) {
    points.clear();
    return;
  }
  average_.response(h_);
  points.resize(nearest_.size());
  for (std::size_t k = 0; k < nearest_.size(); ++k) {
    const std::complex<float> h = h_[nearest_[k]];
    const double degrees = std::arg(h) * 180.0 / std::numbers::pi;
    points[k] = {frequencies[k], std::abs(h),
                 static_cast<float>(dsp::wrap_degrees(degrees))};
  }
}

}  // namespace instruments
