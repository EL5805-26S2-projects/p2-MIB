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
 * @file bin_extrema.cpp
 * @brief The two ready-made sources of compute_bin_extrema().
 *
 * @details
 * Why the extremes and not one sample per bin: taking one sample out of
 * every W (decimating) keeps a pulse of one sample only if it happens to
 * be the chosen one, a chance of 1 in W.  It is aliasing of the display.
 * The minimum and maximum of each bin see every sample, so the pulse
 * always reaches the screen with its full height.
 */

#include "dsp/bin_extrema.h"

namespace dsp {

/**
 * @brief Extremes of the samples of a history.
 *
 * @details
 * The accessor reads by absolute index with sample_history::at(); the
 * available range [begin_index(), end_index()) keeps the reads inside the
 * stored samples, as at() requires.
 *
 * @param history  Source of the samples.
 * @param first    Absolute position of the left edge of bin 0.
 * @param width    Width of each bin, in samples.
 * @param out      One entry per bin.
 */
void bin_extrema(const sample_history& history, double first, double width,
                 std::span<bin_extremum> out) noexcept {
  compute_bin_extrema([&history](std::int64_t n) { return history.at(n); },
                      history.begin_index(), history.end_index(), first, width,
                      out);
}

/**
 * @brief Extremes of the samples of a contiguous array.
 *
 * @details
 * Element i has index i, so the available range is [0, size).
 *
 * @param samples  The samples.
 * @param first    Position of the left edge of bin 0.
 * @param width    Width of each bin, in samples.
 * @param out      One entry per bin.
 */
void bin_extrema(std::span<const float> samples, double first, double width,
                 std::span<bin_extremum> out) noexcept {
  compute_bin_extrema(
      [samples](std::int64_t n) {
        return samples[static_cast<std::size_t>(n)];
      },
      0, static_cast<std::int64_t>(samples.size()), first, width, out);
}

}  // namespace dsp
