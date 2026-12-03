/* Reglas de despliegue de la fase y de las unidades de magnitud del
 * analizador, sin Qt: cuándo se muestra la fase, a qué altura va cada
 * ángulo, qué tramos de la curva se dibujan y en qué unidades se rotula la
 * magnitud.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-13, FR-14). Separar de la GUI lo que se puede
 * probar sin Qt, como en M2 (app::magnitude_scale); el blanqueo de la fase
 * bajo el borde inferior de la magnitud lo eligió Isaac.
 *
 * Modificación: blanqueo relativo al pico de cada curva, con rango
 * elegible.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: Con un micrófono el ruido queda sobre el borde inferior de la
 * escala y su fase aleatoria tapaba la del tono; Isaac pidió que el rango
 * bajo el pico se elija entre 20, 40, 60 y 80 dB, con 40 dB por defecto.
 */

/**
 * @file phase_display.h
 * @brief How the analyzer's phase and magnitude units are displayed.
 */

#ifndef APP_PHASE_DISPLAY_H
#define APP_PHASE_DISPLAY_H

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "app/magnitude_scale.h"
#include "instruments/spectrum_analyzer.h"

namespace app {

/// @brief Vertical divisions of the phase graph: 45 degrees each.
inline constexpr int PHASE_DIVISIONS = 8;
/// @brief Degrees per division of the phase graph.
inline constexpr double DEGREES_PER_DIVISION = 45.0;
/// @brief Ranges below the peak of a curve in which its phase is drawn,
///        in dB, as offered by the GUI.
inline constexpr std::array<double, 4> PHASE_RANGES_DB{20.0, 40.0, 60.0, 80.0};
/// @brief Default range: a tone with microphone noise about 60 dB below
///        shows its phase alone, and H through the equalizer (gains of
///        -12 to +12 dB) shows all of it.
inline constexpr double DEFAULT_PHASE_RANGE_DB = 40.0;

/// @brief Height of @p degrees on the phase graph, from 0 (-180) to 1
///        (180); linear angular axis (FR-14).
[[nodiscard]] double phase_fraction(double degrees);

/**
 * @brief Whether the phase of @p frame is shown.
 *
 * The phase of H compares B with A and needs no trigger; that of X and Y
 * refers to the trigger instant and is shown only when the frame says it
 * is valid (FR-14).  No frame, no phase.
 */
[[nodiscard]] bool phase_shown(const instruments::spectrum_frame* frame,
                               instruments::spectrum_quantity quantity);

/// @brief Points [first, last) of a spectrum drawn as one polyline.
struct phase_run {
  std::size_t first = 0;
  std::size_t last = 0;
};

/**
 * @brief Splits a spectrum into the runs of its phase curve.
 *
 * @details
 * A point is left out (blanked) when its magnitude is zero, below the
 * bottom edge of the magnitude graph, or more than @p range_db below the
 * largest magnitude of @p points: there the phase is that of noise or
 * leakage, random from frame to frame, and it would bury the phase of the
 * components that matter.  The range is relative to each curve, so H
 * (around 0 dB) and X of a quiet signal are treated alike.  A run also
 * ends where two consecutive phases differ by more than 180 degrees,
 * which is a wrap from -180 to 180 and not a real change, so no line
 * crosses the whole graph.
 *
 * @param points    The spectrum.
 * @param scale     Magnitude scale on screen (its bottom edge blanks).
 * @param range_db  Range below the peak that is drawn, in dB.
 * @param runs      Receives the runs, in order.
 */
void phase_runs(std::span<const instruments::spectrum_point> points,
                const magnitude_scale& scale, double range_db,
                std::vector<phase_run>& runs);

/**
 * @brief Unit of the magnitude axis: dBFS or FS for X and Y, dB or a gain
 *        factor for H (FR-13).
 */
[[nodiscard]] std::string_view magnitude_unit(
    bool decibels, instruments::spectrum_quantity quantity);

}  // namespace app

#endif  // APP_PHASE_DISPLAY_H
