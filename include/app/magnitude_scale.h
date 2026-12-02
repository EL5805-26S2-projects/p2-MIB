/* Escala vertical del analizador: magnitud en dB (nivel de referencia y
 * dB/div en secuencia 1-2-5) o lineal (borde superior), su mapeo a la
 * pantalla y el ajuste automático a partir del cuadro actual.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06, FR-13). La interfaz del analizador no tiene
 * autoescala y no puede ampliarse (CI), así que la calcula la GUI con
 * funciones sin Qt que se pueden probar; la regla de la autoescala la
 * eligió Isaac a partir de alternativas presentadas (decisión 2).
 */

/**
 * @file magnitude_scale.h
 * @brief Vertical scale of the spectrum analyzer display.
 */

#ifndef APP_MAGNITUDE_SCALE_H
#define APP_MAGNITUDE_SCALE_H

#include "dsp/scale_sequence.h"
#include "instruments/spectrum_analyzer.h"

namespace app {

/// @brief Divisions of both axes of the analyzer display (FR-13).
inline constexpr int SPECTRUM_DIVISIONS = 10;
/// @brief Smallest and largest dB/div (FR-13).
inline constexpr double MIN_DB_PER_DIVISION = 1.0;
inline constexpr double MAX_DB_PER_DIVISION = 20.0;
/// @brief Step of the reference level chosen by autoscale(), in dB.
inline constexpr double AUTOSCALE_REFERENCE_STEP_DB = 5.0;

/// @brief The dB/div values: 1, 2, 5, 10 and 20.
[[nodiscard]] const dsp::scale_sequence& db_scales();

/// @brief The upper edges autoscale() chooses in linear scale, 1-2-5 from
///        1 µFS to 10 FS.
[[nodiscard]] const dsp::scale_sequence& linear_tops();

/**
 * @brief How magnitudes map to the height of the display.
 *
 * In dB the top edge is reference_db (dBFS for X and Y, dB for H) and the
 * screen spans 10 divisions of db_per_division below it.  In linear scale
 * the screen goes from 0 to linear_top (FS for X and Y, gain for H).
 */
struct magnitude_scale {
  bool decibels = true;
  double reference_db = 0.0;
  double db_per_division = 10.0;
  double linear_top = 1.0;

  bool operator==(const magnitude_scale&) const = default;
};

/**
 * @brief Height of @p magnitude on the display: 0 at the bottom edge, 1
 *        at the top; outside [0, 1] when it falls off the screen.
 *
 * A magnitude of zero in dB gives -1, below the screen.
 */
[[nodiscard]] double magnitude_fraction(double magnitude,
                                        const magnitude_scale& scale);

/**
 * @brief The scale that fits @p frame, keeping dB or linear as in
 *        @p current.
 *
 * In dB, the reference is the multiple of AUTOSCALE_REFERENCE_STEP_DB just
 * above the peak, and dB/div the smallest of db_scales() whose 10
 * divisions reach down to the median of the frame (an estimate of the
 * noise floor), or MAX_DB_PER_DIVISION.  In linear scale, the top is the
 * smallest of linear_tops() not below the peak.  Both spectra of a frame
 * with both count.  A frame without points or with a peak of zero
 * returns @p current.
 */
[[nodiscard]] magnitude_scale autoscale(
    const magnitude_scale& current, const instruments::spectrum_frame& frame);

}  // namespace app

#endif  // APP_MAGNITUDE_SCALE_H
