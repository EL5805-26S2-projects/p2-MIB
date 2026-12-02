/* Rangos de escala del osciloscopio (FR-5) como secuencias 1-2-5, para
 * que la autoescala y los controles de la GUI usen exactamente los mismos
 * valores.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Un solo lugar para los límites de las escalas evita que la
 * autoescala proponga un valor que la GUI no ofrece (M1-06, M1-08).
 */

/**
 * @file scope_scales.h
 * @brief Horizontal and vertical scale ranges of the oscilloscope.
 */

#ifndef INSTRUMENTS_SCOPE_SCALES_H
#define INSTRUMENTS_SCOPE_SCALES_H

#include "dsp/scale_sequence.h"

namespace instruments {

/// Smallest horizontal scale, in s/div (FR-5).
inline constexpr double MIN_SECONDS_PER_DIVISION = 10e-6;
/// Largest horizontal scale, in s/div (FR-5).
inline constexpr double MAX_SECONDS_PER_DIVISION = 1.0;
/// Smallest vertical scale, in FS/div (FR-5).
inline constexpr double MIN_FS_PER_DIVISION = 1e-3;
/// Largest vertical scale, in FS/div (FR-5).
inline constexpr double MAX_FS_PER_DIVISION = 1.0;

/**
 * @brief The horizontal scales: 10 us/div to 1 s/div in 1-2-5 steps.
 *
 * Built once, on the first call (a function-local static, whose
 * initialization C++ makes thread safe), and shared afterwards.
 * @return The sequence of s/div values.
 */
[[nodiscard]] inline const dsp::scale_sequence& time_scales() {
  static const dsp::scale_sequence scales(MIN_SECONDS_PER_DIVISION,
                                          MAX_SECONDS_PER_DIVISION);
  return scales;
}

/**
 * @brief The vertical scales: 1 mFS/div to 1 FS/div in 1-2-5 steps.
 * @return The sequence of FS/div values.
 */
[[nodiscard]] inline const dsp::scale_sequence& vertical_scales() {
  static const dsp::scale_sequence scales(MIN_FS_PER_DIVISION,
                                          MAX_FS_PER_DIVISION);
  return scales;
}

}  // namespace instruments

#endif  // INSTRUMENTS_SCOPE_SCALES_H
