/* Vista provisional de un instrumento: fondo, retícula, título y leyenda
 * de los canales A y B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Esqueleto de la ventana principal (M0-08); cada milestone de
 * instrumento reemplaza su vista por el widget que dibuja sus cuadros.
 */

/**
 * @file instrument_placeholder.cpp
 * @brief Implementation of the placeholder display.
 */

#include "ui/instrument_placeholder.h"

#include <QColor>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QRect>
#include <utility>

#include "instruments/instrument_types.h"
#include "ui/channel_colors.h"

namespace gui {

namespace {

/// Space around the screen for the title and the legend, in pixels.
constexpr int MARGIN = 24;
/// Smallest useful size of the display, in pixels.
constexpr int MIN_WIDTH = 400;
constexpr int MIN_HEIGHT = 300;
/// Horizontal room of one legend entry, in pixels.
constexpr int LEGEND_STEP = 110;

QColor background_color() {
  return QColor(20, 20, 24);
}

QColor grid_color() {
  return QColor(70, 70, 80);
}

QColor frame_color() {
  return QColor(130, 130, 140);
}

QColor text_color() {
  return QColor(210, 210, 210);
}

}  // namespace

instrument_placeholder::instrument_placeholder(QString title,
                                               int horizontal_divisions,
                                               int vertical_divisions,
                                               QWidget* parent)
    : QWidget(parent),
      title_(std::move(title)),
      horizontal_divisions_(horizontal_divisions),
      vertical_divisions_(vertical_divisions) {
  setMinimumSize(MIN_WIDTH, MIN_HEIGHT);
  setAttribute(Qt::WA_OpaquePaintEvent);
}

void instrument_placeholder::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.fillRect(rect(), background_color());

  const QRect area = rect().adjusted(MARGIN, MARGIN, -MARGIN, -MARGIN);
  if (area.width() <= 0 || area.height() <= 0) {
    return;
  }
  draw_graticule(painter, area);
  draw_legend(painter, area);

  painter.setPen(text_color());
  painter.drawText(QRect(area.left(), 0, area.width(), MARGIN),
                   Qt::AlignLeft | Qt::AlignVCenter, title_);
}

void instrument_placeholder::draw_graticule(QPainter& painter,
                                            const QRect& area) const {
  QPen grid(grid_color());
  grid.setStyle(Qt::DotLine);
  painter.setPen(grid);
  for (int i = 1; i < horizontal_divisions_; ++i) {
    const int x = area.left() + i * area.width() / horizontal_divisions_;
    painter.drawLine(x, area.top(), x, area.bottom());
  }
  for (int j = 1; j < vertical_divisions_; ++j) {
    const int y = area.top() + j * area.height() / vertical_divisions_;
    painter.drawLine(area.left(), y, area.right(), y);
  }
  painter.setPen(frame_color());
  painter.drawRect(area);
}

void instrument_placeholder::draw_legend(QPainter& painter,
                                         const QRect& area) const {
  const QRect line(area.left(), area.bottom(), area.width(), MARGIN);
  painter.setPen(gui::channel_color(instruments::channel::a));
  painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, tr("A: entrada"));
  painter.setPen(gui::channel_color(instruments::channel::b));
  painter.drawText(line.adjusted(LEGEND_STEP, 0, 0, 0),
                   Qt::AlignLeft | Qt::AlignVCenter, tr("B: salida"));
}

}  // namespace gui