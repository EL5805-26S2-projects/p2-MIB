/* Plan de evaluación del método híbrido: qué bins de la FFT con relleno se
 * usan, qué tramos de chirp-z cubren las celdas más angostas que un bin, y
 * qué puntos de la rejilla fina caen en cada celda.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25. El método híbrido y la agrupación por grupos contiguos se
 * eligieron en M2-01 y en la decisión 4 de #25
 * (doc/design/analizador-metodo.md); separar el plan del estimador, sin
 * FFTW, y garantizar que ninguna celda quede vacía en lugar de interpolar
 * lo eligió Isaac a partir de alternativas presentadas.
 */

/**
 * @file evaluation_plan.h
 * @brief Where the hybrid spectrum estimator evaluates the DTFT.
 */

#ifndef DSP_EVALUATION_PLAN_H
#define DSP_EVALUATION_PLAN_H

#include <cstddef>
#include <span>
#include <vector>

#include "dsp/frequency_grid.h"

namespace dsp {

/// @brief A uniform run of frequencies evaluated with the chirp-z
///        transform: start + k * step, k = 0 ... points - 1, in Hz.
struct chirp_segment {
  double start;
  double step;
  std::size_t points;
};

/**
 * @class evaluation_plan
 * @brief The fine grid on which the hybrid method evaluates the DTFT of
 *        a window, and the cell of the view each fine point belongs to.
 *
 * @details
 * Given a frequency_grid and the length L of the zero-padded real FFT
 * (bin width F_s / L), each cell of the grid is
 * - wide, if it is at least one bin wide and holds a bin: the bins of the
 *   FFT cover it;
 * - narrow, otherwise.  Each group of contiguous narrow cells is covered
 *   by one chirp_segment from its lower to its upper edge, with a step
 *   strictly smaller than the narrowest cell of the group.
 *
 * The fine grid is every bin inside the view, plus every point of the
 * segments, in ascending order.  A bin inside a narrow cell also counts
 * for that cell, as in the prototype (scripts/analizador/prototipo.py).
 * Cell k holds the fine points in [edges[k], edges[k+1]), the last cell
 * also its upper edge, so cell_offsets() has P + 1 entries and the points
 * of cell k are [cell_offsets()[k], cell_offsets()[k+1]).  Every cell
 * holds at least one fine point: a step smaller than the narrowest cell
 * leaves no room for an empty cell even after rounding, and a cell that
 * gets no bin because of rounding is treated as narrow.
 *
 * The estimator computes the values in "raw order": first the bins
 * first_bin() ... first_bin() + bin_count() - 1, then the points of each
 * segment, segment after segment.  Fine point i is raw value source()[i].
 *
 * DESIGN LORE: The plan holds no FFTW object, so it is cheap to build and
 * test, and scripts/analizador/costo_metodos.cpp measures exactly the
 * segments the program uses (#25, decisions 4 and 7).  It is immutable,
 * like frequency_grid.
 */
class evaluation_plan {
 public:
  /**
   * @param grid        Cells of the view.
   * @param fft_length  L, length of the zero-padded real FFT; even and at
   *                    least 2.
   * @throws std::invalid_argument if @p fft_length is not valid.
   */
  evaluation_plan(const frequency_grid& grid, std::size_t fft_length);

  /// @brief L, length of the zero-padded real FFT.
  [[nodiscard]] std::size_t fft_length() const {
    return fft_length_;
  }
  /// @brief True if some cell is wide, so the FFT must be computed.
  [[nodiscard]] bool uses_fft() const {
    return uses_fft_;
  }
  /// @brief First bin inside the view.
  [[nodiscard]] std::size_t first_bin() const {
    return first_bin_;
  }
  /// @brief Bins used; 0 if uses_fft() is false.
  [[nodiscard]] std::size_t bin_count() const {
    return bin_count_;
  }
  /// @brief The chirp-z segments, ascending.
  [[nodiscard]] std::span<const chirp_segment> segments() const {
    return segments_;
  }
  /// @brief Number of fine points, bins plus segment points.
  [[nodiscard]] std::size_t size() const {
    return frequencies_.size();
  }
  /// @brief Frequencies of the fine points, in Hz, ascending.
  [[nodiscard]] std::span<const double> frequencies() const {
    return frequencies_;
  }
  /// @brief Raw index of each fine point.
  [[nodiscard]] std::span<const std::size_t> source() const {
    return source_;
  }
  /// @brief P + 1 offsets: cell k holds the fine points
  ///        [cell_offsets()[k], cell_offsets()[k+1]).
  [[nodiscard]] std::span<const std::size_t> cell_offsets() const {
    return cell_offsets_;
  }

 private:
  std::size_t fft_length_;
  bool uses_fft_ = false;
  std::size_t first_bin_ = 0;
  std::size_t bin_count_ = 0;
  std::vector<chirp_segment> segments_;
  std::vector<double> frequencies_;
  std::vector<std::size_t> source_;
  std::vector<std::size_t> cell_offsets_;
};

}  // namespace dsp

#endif  // DSP_EVALUATION_PLAN_H
