/* Colores de los canales A y B compartidos por todas las vistas.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El enunciado pide que cada canal tenga el mismo color en el
 * osciloscopio, el analizador y el espectrograma; una sola fuente evita
 * repetir los valores en cada widget.
 */

/**
 * @file channel_colors.h
 * @brief Colour of each channel in every instrument display.
 */

#ifndef UI_CHANNEL_COLORS_H
#define UI_CHANNEL_COLORS_H

#include <QColor>

#include "instruments/instrument_types.h"

/**
 * @namespace gui
 * @brief Widgets of the instruments (Qt only lives here).
 *
 * DESIGN LORE: Not called "ui" because MainWindow already has a member
 * named ui, which would hide the namespace inside its methods.
 */
namespace gui {

/// @brief Colour of channel @p c: amber for A, cyan for B, as on bench
///        oscilloscopes, and both readable on a dark background.
[[nodiscard]] inline QColor channel_color(instruments::channel c) {
  return c == instruments::channel::a ? QColor(255, 200, 0)
                                      : QColor(0, 190, 255);
}

}  // namespace gui

#endif  // UI_CHANNEL_COLORS_H