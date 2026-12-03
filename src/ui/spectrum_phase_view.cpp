/* Gráfica de fase del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04), ver include/ui/spectrum_phase_view.h.
 *
 * Modificación: rango de la fase visible bajo el pico.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: ver include/ui/spectrum_phase_view.h.
 */

/**
 * @file spectrum_phase_view.cpp
 * @brief Implementation of the analyzer's phase graph.
 */

#include "ui/spectrum_phase_view.h"

#include <QPainter>
#include <QPen>
#include <QPointF>

#include "app/frequency_navigation.h"
#include "dsp/frequency_grid.h"
#include "ui/channel_colors.h"
#include "ui/graticule.h"
#include "ui/spectrum_view.h"

namespace gui {

namespace {

/// Space above and below the screen for labels, in pixels.
constexpr int MARGIN_TOP = 20;
constexpr int MARGIN_BOTTOM = 8;
/// Smallest useful height of the widget, in pixels.
constexpr int MIN_HEIGHT = 160;

}  // namespace

spectrum_phase_view::spectrum_phase_view(const spectrum_view& magnitude,
                                         QWidget* parent)
    : QWidget(parent), magnitude_(magnitude) {
  setMinimumHeight(MIN_HEIGHT);
  setAttribute(Qt::WA_OpaquePaintEvent);
}

void spectrum_phase_view::set_display_settings(
    const instruments::spectrum_settings& settings) {
  settings_ = settings;
  update();
}

void spectrum_phase_view::set_magnitude_scale(
    const app::magnitude_scale& scale) {
  scale_ = scale;
  update();
}

void spectrum_phase_view::set_phase_range(double range_db) {
  range_db_ = range_db;
  update();
}

QRect spectrum_phase_view::screen_area() const noexcept {
  return rect().adjusted(spectrum_view::MARGIN_LEFT, MARGIN_TOP,
                         -spectrum_view::MARGIN_RIGHT, -MARGIN_BOTTOM);
}

void spectrum_phase_view::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.fillRect(rect(), background_color());
  const QRect area = screen_area();
  if (area.width() <= 0 || area.height() <= 0) {
    return;
  }
  draw_graticule(painter, area, app::FREQUENCY_DIVISIONS, app::PHASE_DIVISIONS);
  const instruments::spectrum_frame* frame = magnitude_.frame();
  const bool shown = app::phase_shown(frame, settings_.quantity);
  if (shown) {
    painter.save();
    painter.setClipRect(area);
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (!frame->output_points.empty()) {
      draw_phase(painter, frame->points, instruments::channel::a, area);
      draw_phase(painter, frame->output_points, instruments::channel::b, area);
    } else {
      draw_phase(painter, frame->points,
                 settings_.quantity == instruments::spectrum_quantity::output
                     ? instruments::channel::b
                     : instruments::channel::a,
                 area);
    }
    painter.restore();
  }
  draw_labels(painter, area, shown);
}

/**
 * @brief One polyline per run of the curve; a run of one point is a dot.
 */
void spectrum_phase_view::draw_phase(
    QPainter& painter, const std::vector<instruments::spectrum_point>& points,
    instruments::channel c, const QRect& area) {
  app::phase_runs(points, scale_, range_db_, runs_);
  const dsp::frequency_view view = dsp::view_of(settings_);
  QPen pen(channel_color(c));
  pen.setWidthF(1.5);
  painter.setPen(pen);
  for (const app::phase_run& run : runs_) {
    polyline_.resize(static_cast<qsizetype>(run.last - run.first));
    for (std::size_t k = run.first; k < run.last; ++k) {
      const double x =
          area.left() +
          app::frequency_fraction(points[k].frequency, view) * area.width();
      const double y = area.bottom() + 1.0 -
                       app::phase_fraction(points[k].phase) * area.height();
      polyline_[static_cast<qsizetype>(k - run.first)] = QPointF(x, y);
    }
    if (polyline_.size() == 1) {
      painter.drawPoint(polyline_.front());
    } else {
      painter.drawPolyline(polyline_);
    }
  }
}

void spectrum_phase_view::draw_labels(QPainter& painter, const QRect& area,
                                      bool shown) const {
  painter.setPen(text_color());
  const QRect top(area.left(), 0, area.width(), MARGIN_TOP - 2);
  painter.drawText(top, Qt::AlignLeft | Qt::AlignVCenter,
                   tr("Fase, %1°/div, hasta %2 dB bajo el pico")
                       .arg(app::DEGREES_PER_DIVISION)
                       .arg(range_db_));
  const QRect left_top(0, area.top() - 8, spectrum_view::MARGIN_LEFT - 4, 16);
  painter.drawText(left_top, Qt::AlignRight | Qt::AlignVCenter,
                   QStringLiteral("180°"));
  painter.drawText(left_top.translated(0, area.height() / 2),
                   Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("0°"));
  painter.drawText(left_top.translated(0, area.height()),
                   Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("-180°"));
  if (!shown && magnitude_.frame() != nullptr) {
    painter.drawText(area, Qt::AlignCenter,
                     tr("La fase de X y Y requiere disparo (modo normal o "
                        "único)"));
  }
}

}  // namespace gui
