/* Reducción de la rejilla fina a un valor por celda: el valor complejo de
 * mayor magnitud de cada celda.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 3 (dos etapas). Que la segunda etapa sea una
 * función libre que entrega el valor complejo, y no solo la magnitud, lo
 * eligió Isaac a partir de alternativas presentadas: M3 obtiene la fase y
 * la reduce igual sobre H = Y/X.
 *
 * Modificación: sobrecarga que entrega además el punto fino elegido.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02): la fase referida al disparo necesita la
 * frecuencia de ese punto fino y sus vecinos (dsp::trigger_phases).
 */

/**
 * @file cell_peaks.h
 * @brief Largest-magnitude value of each cell of the fine grid.
 */

#ifndef DSP_CELL_PEAKS_H
#define DSP_CELL_PEAKS_H

#include <complex>
#include <cstddef>
#include <span>

namespace dsp {

/**
 * @brief For each cell k, out[k] = the value of largest magnitude among
 *        values[offsets[k]] ... values[offsets[k+1] - 1].
 *
 * The magnitude of the result is the maximum per cell of M2-01, which
 * bounds the scalloping between fine points; its argument is the phase at
 * that fine point.  Ties keep the first value.  Allocates nothing.
 *
 * @param values   Values on the fine grid (see dsp::evaluation_plan).
 * @param offsets  P + 1 non-decreasing offsets into @p values.
 * @param out      P values.
 * @pre out.size() + 1 == offsets.size(), offsets.back() <= values.size()
 *      and every cell non-empty.  Checked with assert().
 */
void cell_peaks(std::span<const std::complex<float>> values,
                std::span<const std::size_t> offsets,
                std::span<std::complex<float>> out);

/**
 * @brief As above, and also writes in indices[k] the fine point chosen for
 *        cell k (an index into @p values).
 *
 * @param values   Values on the fine grid.
 * @param offsets  P + 1 non-decreasing offsets into @p values.
 * @param out      P values.
 * @param indices  P indices.
 * @pre As above, and indices.size() == out.size().
 */
void cell_peaks(std::span<const std::complex<float>> values,
                std::span<const std::size_t> offsets,
                std::span<std::complex<float>> out,
                std::span<std::size_t> indices);

}  // namespace dsp

#endif  // DSP_CELL_PEAKS_H
