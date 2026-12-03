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
 */

/**
 * @file phase_display.h
 * @brief How the analyzer's phase and magnitude units are displayed.
 */

#ifndef APP_PHASE_DISPLAY_H
#define APP_PHASE_DISPLAY_H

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
 * A point is left out when its magnitude is zero or below the bottom edge
 * of the magnitude graph: there the phase is that of noise.  A run also
 * ends where two consecutive phases differ by more than 180 degrees,
 * which is a wrap from -180 to 180 and not a real change, so no line
 * crosses the whole graph.
 *
 * @param points  The spectrum.
 * @param scale   Magnitude scale on screen (its bottom edge blanks).
 * @param runs    Receives the runs, in order.
 */
void phase_runs(std::span<const instruments::spectrum_point> points,
                const magnitude_scale& scale, std::vector<phase_run>& runs);

/**
 * @brief Unit of the magnitude axis: dBFS or FS for X and Y, dB or a gain
 *        factor for H (FR-13).
 */
[[nodiscard]] std::string_view magnitude_unit(
    bool decibels, instruments::spectrum_quantity quantity);

}  // namespace app

#endif  // APP_PHASE_DISPLAY_H
