/* Formato de las escalas para la pantalla: segundos con su prefijo (s, ms,
 * µs), amplitudes en FS o mFS y frecuencias en Hz o kHz.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: La pantalla y los controles del osciloscopio muestran las
 * mismas escalas con el mismo formato (M1-07, M1-08).
 *
 * Modificación: frecuencias en Hz o kHz.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: La pantalla y los controles del analizador muestran el eje
 * de frecuencia con el mismo formato (#27, #28).
 */

/**
 * @file unit_format.h
 * @brief Human-readable scale values for the instrument displays.
 */

#ifndef UI_UNIT_FORMAT_H
#define UI_UNIT_FORMAT_H

#include <QString>
#include <cmath>

namespace gui {

/**
 * @brief A time with the largest prefix that keeps it at or above 1.
 *
 * Examples: 0.5 -> "500 ms", 2e-5 -> "20 µs", 1 -> "1 s".  Three
 * significant digits are enough for 1-2-5 scales and positions.
 * @param seconds  Time in seconds.
 * @return The text.
 */
[[nodiscard]] inline QString format_seconds(double seconds) {
  const double a = std::fabs(seconds);
  if (a >= 1.0 || a == 0.0) {
    return QString::number(seconds, 'g', 3) + QStringLiteral(" s");
  }
  if (a >= 1e-3) {
    return QString::number(seconds * 1e3, 'g', 3) + QStringLiteral(" ms");
  }
  return QString::number(seconds * 1e6, 'g', 3) + QStringLiteral(" µs");
}

/**
 * @brief An amplitude in FS, or in mFS below 0.1 FS.
 *
 * Examples: 0.5 -> "0.5 FS", 0.02 -> "20 mFS".
 * @param fs  Amplitude in full-scale units.
 * @return The text.
 */
[[nodiscard]] inline QString format_full_scale(double fs) {
  if (std::fabs(fs) >= 0.1 || fs == 0.0) {
    return QString::number(fs, 'g', 3) + QStringLiteral(" FS");
  }
  return QString::number(fs * 1e3, 'g', 3) + QStringLiteral(" mFS");
}

/**
 * @brief A frequency in Hz, or in kHz from 1 kHz on.
 *
 * Examples: 20 -> "20 Hz", 1250 -> "1.25 kHz", 24000 -> "24 kHz".  Three
 * significant digits, as for the other scales.
 * @param hertz  Frequency in Hz.
 * @return The text.
 */
[[nodiscard]] inline QString format_hertz(double hertz) {
  if (std::fabs(hertz) >= 1e3) {
    return QString::number(hertz * 1e-3, 'g', 3) + QStringLiteral(" kHz");
  }
  return QString::number(hertz, 'g', 3) + QStringLiteral(" Hz");
}

}  // namespace gui

#endif  // UI_UNIT_FORMAT_H
