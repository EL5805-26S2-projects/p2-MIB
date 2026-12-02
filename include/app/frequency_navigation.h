/* Vista de frecuencia del analizador en la GUI: posición de una frecuencia
 * en la pantalla y frecuencia de una posición, uniformes en la escala del
 * eje.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06, FR-12): la pantalla ubica los puntos con la
 * misma coordenada que la rejilla; sin Qt, para poder probarlo.
 *
 * Modificación: ampliar, reducir y desplazar la vista sin salir de los
 * límites permitidos.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28 (M2-07, FR-12). Ampliar y reducir por 2 alrededor del
 * centro y desplazar una división, en la escala del eje y siempre a través
 * de dsp::sanitize(), lo eligió Isaac a partir de alternativas presentadas
 * (decisión 3).
 */

/**
 * @file frequency_navigation.h
 * @brief Frequency axis of the analyzer display and its navigation.
 */

#ifndef APP_FREQUENCY_NAVIGATION_H
#define APP_FREQUENCY_NAVIGATION_H

#include "dsp/frequency_grid.h"

namespace app {

/// @brief Factor of one "Ampliar" (the span is halved) and one "Reducir"
///        (doubled), on the scale of the axis.
inline constexpr double ZOOM_FACTOR = 2.0;
/// @brief Divisions of the screen, and the shift of one "desplazar": one
///        division, a tenth of the span on the scale of the axis.
inline constexpr int FREQUENCY_DIVISIONS = 10;

/**
 * @brief Horizontal position of @p f on the display of @p view: 0 at F1, 1
 *        at F2, uniform on the scale of the axis (FR-12).
 */
[[nodiscard]] double frequency_fraction(double f,
                                        const dsp::frequency_view& view);

/// @brief Frequency at horizontal position @p fraction of @p view; the
///        inverse of frequency_fraction().
[[nodiscard]] double frequency_at(double fraction,
                                  const dsp::frequency_view& view);

/**
 * @brief @p view with its span on the scale of the axis multiplied by
 *        @p factor around its centre, made valid with dsp::sanitize().
 *
 * factor < 1 zooms in (down to the narrowest view), factor > 1 zooms out
 * (up to the whole band).
 */
[[nodiscard]] dsp::frequency_view zoom(const dsp::frequency_view& view,
                                       double factor, double sample_rate);

/**
 * @brief @p view shifted by @p divisions tenths of its span on the scale
 *        of the axis (positive to the right), keeping its span: it stops
 *        at the lowest frequency of the axis and at F_s / 2.
 */
[[nodiscard]] dsp::frequency_view pan(const dsp::frequency_view& view,
                                      double divisions, double sample_rate);

}  // namespace app

#endif  // APP_FREQUENCY_NAVIGATION_H
