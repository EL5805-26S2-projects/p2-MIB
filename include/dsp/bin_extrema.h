/* Mínimo y máximo de las muestras de cada intervalo (por ejemplo, de cada
 * pixel), con bordes fraccionarios y cada muestra en exactamente un
 * intervalo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Cuando la pantalla abarca más muestras que pixeles, dibujar
 * el mínimo y el máximo de cada pixel conserva los eventos breves (NFR-5,
 * M1-04); el espectrograma usa la misma reducción por máximo (NFR-21).
 */

/**
 * @file bin_extrema.h
 * @brief Minimum and maximum of the samples of each bin.
 */

#ifndef DSP_BIN_EXTREMA_H
#define DSP_BIN_EXTREMA_H

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

#include "dsp/sample_history.h"

namespace dsp {

/**
 * @struct bin_extremum
 * @brief Minimum and maximum of the samples of one bin, and where they
 *        are.
 *
 * The indices let the caller place the minimum and the maximum at their
 * own instants, in the order they happened, so a trace built from them
 * keeps its vertices in non-decreasing time.
 */
struct bin_extremum {
  float minimum = 0.0f;        ///< Smallest sample of the bin.
  float maximum = 0.0f;        ///< Largest sample of the bin.
  std::int64_t min_index = 0;  ///< Index of the (first) smallest sample.
  std::int64_t max_index = 0;  ///< Index of the (first) largest sample.
  std::size_t count = 0;       ///< Samples in the bin.

  /// @brief Whether no sample fell in the bin.
  [[nodiscard]] bool empty() const noexcept {
    return count == 0;
  }
};

/**
 * @brief Computes the extremes of consecutive bins of a sampled signal.
 *
 * @details
 * Bin k covers the positions [e_k, e_{k+1}) with e_k = first + k * width,
 * and holds the samples whose index n satisfies e_k <= n < e_{k+1}, i.e.
 * n from ceil(e_k) to ceil(e_{k+1}) - 1.  Since the edges are shared by
 * neighbouring bins, every sample between the first and the last edge
 * falls in exactly one bin: none is skipped and none is counted twice,
 * whatever the width.  This is what keeps a one-sample pulse on screen at
 * any scale (NFR-5).  A bin narrower than one sample may hold none
 * (empty()).
 *
 * The edges are computed from k each time (not by adding the width
 * repeatedly), so rounding errors do not accumulate over thousands of
 * bins.
 *
 * Cost: one comparison pair per sample in the range, plus O(1) per bin.
 *
 * @tparam Accessor  Callable as float(std::int64_t index).
 * @param sample           Returns the sample with a given index.
 * @param available_begin  First index that exists.
 * @param available_end    One past the last index that exists; samples
 *                         outside [available_begin, available_end) are
 *                         left out of their bin.
 * @param first            Position of the left edge of bin 0, in samples.
 * @param width            Width of each bin, in samples; must be positive
 *                         (otherwise every bin comes out empty).
 * @param out              One entry per bin, overwritten.
 */
template <typename Accessor>
void compute_bin_extrema(Accessor&& sample, std::int64_t available_begin,
                         std::int64_t available_end, double first, double width,
                         std::span<bin_extremum> out) noexcept {
  if (!(width > 0.0) || !std::isfinite(first)) {
    for (auto& bin : out) {
      bin = bin_extremum{};
    }
    return;
  }
  // First sample of bin 0: the smallest index at or after its left edge.
  auto begin = static_cast<std::int64_t>(std::ceil(first));
  for (std::size_t k = 0; k < out.size(); ++k) {
    // Right edge of bin k = left edge of bin k + 1.
    const double edge = first + static_cast<double>(k + 1) * width;
    const auto end = static_cast<std::int64_t>(std::ceil(edge));
    bin_extremum bin;
    // Only the part of [begin, end) where samples exist.
    const std::int64_t lo = begin > available_begin ? begin : available_begin;
    const std::int64_t hi = end < available_end ? end : available_end;
    for (std::int64_t n = lo; n < hi; ++n) {
      const float x = sample(n);
      if (bin.count == 0 || x < bin.minimum) {
        bin.minimum = x;
        bin.min_index = n;
      }
      if (bin.count == 0 || x > bin.maximum) {
        bin.maximum = x;
        bin.max_index = n;
      }
      ++bin.count;
    }
    out[k] = bin;
    begin = end;  // the next bin starts where this one ended
  }
}

/**
 * @brief Bin extremes of the samples kept in a dsp::sample_history.
 *
 * Samples outside [history.begin_index(), history.end_index()) are left
 * out, so bins over the part of the screen without signal come out empty.
 *
 * @param history  Source of the samples, by absolute index.
 * @param first    Position (absolute index) of the left edge of bin 0.
 * @param width    Width of each bin, in samples; must be positive.
 * @param out      One entry per bin, overwritten.
 */
void bin_extrema(const sample_history& history, double first, double width,
                 std::span<bin_extremum> out) noexcept;

/**
 * @brief Bin extremes of a contiguous array, whose element i has index i.
 *
 * @param samples  The samples.
 * @param first    Position of the left edge of bin 0 (0 = samples[0]).
 * @param width    Width of each bin, in samples; must be positive.
 * @param out      One entry per bin, overwritten.
 */
void bin_extrema(std::span<const float> samples, double first, double width,
                 std::span<bin_extremum> out) noexcept;

}  // namespace dsp

#endif  // DSP_BIN_EXTREMA_H
