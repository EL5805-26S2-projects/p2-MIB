/* Vista de frecuencia del analizador en la GUI: posición de una frecuencia
 * en la pantalla y frecuencia de una posición, uniformes en la escala del
 * eje.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06, FR-12): la pantalla ubica los puntos con la
 * misma coordenada que la rejilla; sin Qt, para poder probarlo.
 */

/**
 * @file frequency_navigation.h
 * @brief Frequency axis of the analyzer display.
 */

#ifndef APP_FREQUENCY_NAVIGATION_H
#define APP_FREQUENCY_NAVIGATION_H

#include "dsp/frequency_grid.h"

namespace app {

/// @brief Divisions of the frequency axis on the screen.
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

}  // namespace app

#endif  // APP_FREQUENCY_NAVIGATION_H
