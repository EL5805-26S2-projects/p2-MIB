/* Plan de evaluación del método híbrido.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, ver include/dsp/evaluation_plan.h.
 */

/**
 * @file evaluation_plan.cpp
 * @brief Implementation of dsp::evaluation_plan.
 */

#include "dsp/evaluation_plan.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace dsp {

namespace {

/// Frequency of bin @p k of a real FFT of @p length at @p sample_rate.
double bin_frequency(std::size_t k, double sample_rate, std::size_t length) {
  return static_cast<double>(k) * sample_rate / static_cast<double>(length);
}

/// True if @p f lies in cell @p k of @p edges; the last cell is closed.
bool in_cell(double f, std::span<const double> edges, std::size_t k) {
  const bool last = k + 2 == edges.size();
  return f >= edges[k] && (f < edges[k + 1] || (last && f == edges[k + 1]));
}

}  // namespace

evaluation_plan::evaluation_plan(const frequency_grid& grid,
                                 std::size_t fft_length)
    : fft_length_{fft_length} {
  if (fft_length < 2 || fft_length % 2 != 0) {
    throw std::invalid_argument(
        "evaluation_plan: the FFT length must be even and at least 2");
  }
  const double fs = grid.sample_rate();
  const double bin_width = fs / static_cast<double>(fft_length);
  const std::span<const double> edges = grid.edges();
  const std::size_t cells = grid.size();
  const double low = edges.front();
  const double high = edges.back();

  // Bins inside [low, high], decided on the same computed frequencies
  // that are later assigned to the cells.
  const std::size_t last_bin = fft_length / 2;
  auto first = static_cast<std::size_t>(std::ceil(low / bin_width));
  while (first > 0 && bin_frequency(first - 1, fs, fft_length) >= low) {
    --first;
  }
  while (first <= last_bin && bin_frequency(first, fs, fft_length) < low) {
    ++first;
  }
  auto end = std::min(
      static_cast<std::size_t>(std::floor(high / bin_width)) + 1, last_bin + 1);
  while (end > first && bin_frequency(end - 1, fs, fft_length) > high) {
    --end;
  }
  while (end <= last_bin && bin_frequency(end, fs, fft_length) <= high) {
    ++end;
  }
  end = std::max(end, first);

  // A cell is narrow if it is less than a bin wide, or if rounding left it
  // without a bin.
  std::vector<bool> narrow(cells, false);
  std::size_t bin = first;
  for (std::size_t k = 0; k < cells; ++k) {
    bool has_bin = false;
    while (bin < end && in_cell(bin_frequency(bin, fs, fft_length), edges, k)) {
      has_bin = true;
      ++bin;
    }
    narrow[k] = edges[k + 1] - edges[k] < bin_width || !has_bin;
  }

  uses_fft_ = std::find(narrow.begin(), narrow.end(), false) != narrow.end();
  if (uses_fft_) {
    first_bin_ = first;
    bin_count_ = end - first;
  }

  // One segment per group of contiguous narrow cells (#25, decision 4).
  std::vector<double> segment_ends;
  for (std::size_t k0 = 0; k0 < cells;) {
    if (!narrow[k0]) {
      ++k0;
      continue;
    }
    std::size_t k1 = k0;
    double narrowest = edges[k0 + 1] - edges[k0];
    while (k1 + 1 < cells && narrow[k1 + 1]) {
      ++k1;
      narrowest = std::min(narrowest, edges[k1 + 1] - edges[k1]);
    }
    assert(narrowest > 0.0);
    const double a = edges[k0];
    const double b = edges[k1 + 1];
    // floor + 2 makes the step strictly smaller than the narrowest cell.
    const auto points =
        static_cast<std::size_t>(std::floor((b - a) / narrowest)) + 2;
    segments_.push_back({a, (b - a) / static_cast<double>(points - 1), points});
    segment_ends.push_back(b);
    k0 = k1 + 1;
  }

  // Raw order: bins, then the points of each segment.
  std::vector<double> raw;
  raw.reserve(bin_count_);
  for (std::size_t i = 0; i < bin_count_; ++i) {
    raw.push_back(bin_frequency(first_bin_ + i, fs, fft_length));
  }
  for (std::size_t g = 0; g < segments_.size(); ++g) {
    const chirp_segment& s = segments_[g];
    for (std::size_t i = 0; i < s.points; ++i) {
      // Clamped so that rounding never pushes the last point out of its
      // group (or out of the view).
      raw.push_back(
          std::min(s.start + s.step * static_cast<double>(i), segment_ends[g]));
    }
  }

  source_.resize(raw.size());
  std::iota(source_.begin(), source_.end(), std::size_t{0});
  std::stable_sort(
      source_.begin(), source_.end(),
      [&raw](std::size_t i, std::size_t j) { return raw[i] < raw[j]; });
  frequencies_.reserve(raw.size());
  for (const std::size_t i : source_) {
    frequencies_.push_back(raw[i]);
  }

  cell_offsets_.resize(cells + 1);
  for (std::size_t k = 0; k < cells; ++k) {
    cell_offsets_[k] = static_cast<std::size_t>(
        std::lower_bound(frequencies_.begin(), frequencies_.end(), edges[k]) -
        frequencies_.begin());
  }
  cell_offsets_[cells] = static_cast<std::size_t>(
      std::upper_bound(frequencies_.begin(), frequencies_.end(), high) -
      frequencies_.begin());
  assert(cell_offsets_.front() == 0 &&
         cell_offsets_.back() == frequencies_.size());
}

}  // namespace dsp
