/* Dibujo de la barra de color y sus niveles dBFS.
 *
 * Modificación: separar el rótulo dBFS de la barra de color.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: el rótulo se superponía con los colores de la escala.
 */

/*
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #41 (FR-19): presentar en la GUI la escala usada por la
 * imagen del espectrograma.
 */

#include "ui/spectrogram_scale_bar.h"

#include <QColor>
#include <QPainter>
#include <QRect>
#include <QString>
#include <algorithm>

#include "ui/graticule.h"
#include "ui/spectrogram_color_map.h"

namespace gui {

void spectrogram_scale_bar::draw(QPainter& painter, const QRect& area,
                                 const spectrogram_color_map& color_map,
                                 double upper_dbfs, double range_db) const {
  if (area.width() <= 0 || area.height() <= 0) {
    return;
  }
  range_db = std::clamp(std::isfinite(range_db) ? range_db : 80.0, MIN_RANGE_DB,
                        MAX_RANGE_DB);
  const QRect bar = area.adjusted(2, 26, -34, 0);
  for (int y = 0; y < bar.height(); ++y) {
    const double position =
        1.0 - static_cast<double>(y) / std::max(bar.height() - 1, 1);
    const rgb_color color = color_map.color_at(position);
    painter.setPen(QColor(color.red, color.green, color.blue));
    painter.drawLine(bar.left(), bar.top() + y, bar.right(), bar.top() + y);
  }
  painter.setPen(text_color());
  painter.drawRect(bar);
  painter.drawText(QRect(bar.right() + 3, bar.top() - 7, 34, 16),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(upper_dbfs, 'g', 3));
  painter.drawText(QRect(bar.right() + 3, bar.bottom() - 8, 34, 16),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(upper_dbfs - range_db, 'g', 3));
  painter.drawText(QRect(area.left(), area.top(), area.width(), 18),
                   Qt::AlignHCenter | Qt::AlignVCenter, QStringLiteral("dBFS"));
}

}  // namespace gui
