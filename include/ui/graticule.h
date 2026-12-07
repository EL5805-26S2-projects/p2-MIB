/* Elementos comunes de las pantallas de los instrumentos: colores del
 * fondo y la retícula, dibujo de la retícula y leyenda de los canales.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El osciloscopio, el analizador y el espectrograma dibujan la
 * misma retícula y la misma leyenda; tenerlas en un solo lugar evita
 * duplicar código entre sus widgets (M1-07).
 */

/**
 * @file graticule.h
 * @brief Graticule, legend and colours shared by the instrument displays.
 */

#ifndef UI_GRATICULE_H
#define UI_GRATICULE_H

#include <QColor>

class QPainter;
class QRect;

namespace gui {

/// @brief Background of the instrument screens.
[[nodiscard]] inline QColor background_color() {
  return QColor(20, 20, 24);
}

/// @brief Dotted lines of the graticule.
[[nodiscard]] inline QColor grid_color() {
  return QColor(70, 70, 80);
}

/// @brief Border of the screen and centre axes.
[[nodiscard]] inline QColor frame_color() {
  return QColor(130, 130, 140);
}

/// @brief Titles, labels and readouts.
[[nodiscard]] inline QColor text_color() {
  return QColor(210, 210, 210);
}

/**
 * @brief Draws a graticule of @p horizontal_divisions x
 *        @p vertical_divisions inside @p area.
 *
 * @details
 * Dotted lines separate the divisions and a solid frame surrounds the
 * screen.  Line k is at area.left() + k * width / divisions, computed with
 * integers so that the last line falls exactly on the border whatever the
 * size.  The caller sets nothing on the painter; the pen is restored by
 * the next drawing call of the caller.
 *
 * @param painter               Painter of the widget.
 * @param area                  Screen rectangle, in pixels.
 * @param horizontal_divisions  Columns (10 for the oscilloscope).
 * @param vertical_divisions    Rows (8 for the oscilloscope).
 */
void draw_graticule(QPainter& painter, const QRect& area,
                    int horizontal_divisions, int vertical_divisions);

/**
 * @brief Writes "A: entrada" and "B: salida" in the channel colours.
 * @param painter  Painter of the widget.
 * @param line     Rectangle of one text line where the legend goes.
 */
void draw_channel_legend(QPainter& painter, const QRect& line);

}  // namespace gui

#endif  // UI_GRATICULE_H
