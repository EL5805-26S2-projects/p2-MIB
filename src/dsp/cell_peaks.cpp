/* Reducción de la rejilla fina a un valor por celda.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, ver include/dsp/cell_peaks.h.
 *
 * Modificación: sobrecarga que entrega además el punto fino elegido.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02), ver include/dsp/cell_peaks.h.
 */

/**
 * @file cell_peaks.cpp
 * @brief Implementation of dsp::cell_peaks.
 */

#include "dsp/cell_peaks.h"

#include <cassert>

namespace dsp {

namespace {

/// Index of the largest magnitude in values[begin, end); ties keep the
/// first.
std::size_t peak_of(std::span<const std::complex<float>> values,
                    std::size_t begin, std::size_t end) {
  assert(begin < end);
  std::size_t best = begin;
  float best_norm = std::norm(values[begin]);
  for (std::size_t i = begin + 1; i < end; ++i) {
    const float n = std::norm(values[i]);
    if (n > best_norm) {
      best_norm = n;
      best = i;
    }
  }
  return best;
}

}  // namespace

void cell_peaks(std::span<const std::complex<float>> values,
                std::span<const std::size_t> offsets,
                std::span<std::complex<float>> out) {
  assert(out.size() + 1 == offsets.size());
  assert(offsets.back() <= values.size());
  for (std::size_t k = 0; k < out.size(); ++k) {
    out[k] = values[peak_of(values, offsets[k], offsets[k + 1])];
  }
}

void cell_peaks(std::span<const std::complex<float>> values,
                std::span<const std::size_t> offsets,
                std::span<std::complex<float>> out,
                std::span<std::size_t> indices) {
  assert(out.size() + 1 == offsets.size());
  assert(indices.size() == out.size());
  assert(offsets.back() <= values.size());
  for (std::size_t k = 0; k < out.size(); ++k) {
    indices[k] = peak_of(values, offsets[k], offsets[k + 1]);
    out[k] = values[indices[k]];
  }
}

}  // namespace dsp
