/* Vista provisional de un instrumento: fondo, retícula, título y leyenda
 * de los canales A y B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Esqueleto de la ventana principal (M0-08); cada milestone de
 * instrumento reemplaza su vista por el widget que dibuja sus cuadros.
 *
 * Modificación: la retícula, la leyenda y los colores pasan a graticule.h.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Reutilizarlos en los widgets de los instrumentos sin
 * duplicar código (M1-07).
 */

/**
 * @file instrument_placeholder.cpp
 * @brief Implementation of the placeholder display.
 */

#include "ui/instrument_placeholder.h"

#include <QPaintEvent>
#include <QPainter>
#include <QRect>
#include <utility>

#include "ui/graticule.h"

namespace gui {

namespace {

/// Space around the screen for the title and the legend, in pixels.
constexpr int MARGIN = 24;
/// Smallest useful size of the display, in pixels.
constexpr int MIN_WIDTH = 400;
constexpr int MIN_HEIGHT = 300;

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
  draw_graticule(painter, area, horizontal_divisions_, vertical_divisions_);
  draw_channel_legend(painter,
                      QRect(area.left(), area.bottom(), area.width(), MARGIN));

  painter.setPen(text_color());
  painter.drawText(QRect(area.left(), 0, area.width(), MARGIN),
                   Qt::AlignLeft | Qt::AlignVCenter, title_);
}

}  // namespace gui