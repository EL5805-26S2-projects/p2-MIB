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
 * @file graticule.cpp
 * @brief Drawing of the graticule and the channel legend.
 *
 * @details
 * Moved out of gui::instrument_placeholder (M0-08) without changing what
 * it draws, so that every instrument widget uses the same code.
 */

#include "ui/graticule.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPen>
#include <QRect>

#include "instruments/instrument_types.h"
#include "ui/channel_colors.h"

namespace gui {

namespace {

/// Horizontal room of one legend entry, in pixels.
constexpr int LEGEND_STEP = 110;

}  // namespace

/**
 * @brief Dotted division lines and a solid frame.
 *
 * @details
 * Vertical line i (1 .. H - 1) is at x = left + i * width / H and
 * horizontal line j (1 .. V - 1) at y = top + j * height / V; the
 * borders (i = 0, H and j = 0, V) are drawn by the frame.  Integer
 * arithmetic keeps every line on a whole pixel, as sharp as possible.
 *
 * @param painter               Painter of the widget.
 * @param area                  Screen rectangle.
 * @param horizontal_divisions  Columns.
 * @param vertical_divisions    Rows.
 */
void draw_graticule(QPainter& painter, const QRect& area,
                    int horizontal_divisions, int vertical_divisions) {
  QPen grid(grid_color());
  grid.setStyle(Qt::DotLine);
  painter.setPen(grid);
  for (int i = 1; i < horizontal_divisions; ++i) {
    const int x = area.left() + i * area.width() / horizontal_divisions;
    painter.drawLine(x, area.top(), x, area.bottom());
  }
  for (int j = 1; j < vertical_divisions; ++j) {
    const int y = area.top() + j * area.height() / vertical_divisions;
    painter.drawLine(area.left(), y, area.right(), y);
  }
  painter.setPen(frame_color());
  painter.drawRect(area);
}

/**
 * @brief Legend of both channels in their colours.
 *
 * @details
 * The texts go through QCoreApplication::translate, as tr() did in the
 * placeholder, so they stay translatable from a free function.
 *
 * @param painter  Painter of the widget.
 * @param line     Rectangle of the text line.
 */
void draw_channel_legend(QPainter& painter, const QRect& line) {
  painter.setPen(channel_color(instruments::channel::a));
  painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter,
                   QCoreApplication::translate("gui", "A: entrada"));
  painter.setPen(channel_color(instruments::channel::b));
  painter.drawText(line.adjusted(LEGEND_STEP, 0, 0, 0),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QCoreApplication::translate("gui", "B: salida"));
}

}  // namespace gui
