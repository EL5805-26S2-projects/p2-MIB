/* Pantalla del osciloscopio: dibuja la retícula de 10 x 8, las trazas de
 * A y B con sus escalas y posiciones, y las marcas del disparo, con los
 * cuadros que llegan por el enlace con el hilo de los instrumentos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: FR-4 a FR-6 y NFR-3: mostrar los cuadros del osciloscopio a
 * al menos 20 por segundo e informar el ancho P en pixeles (M1-07).
 */

/**
 * @file scope_view.cpp
 * @brief Implementation of the oscilloscope display.
 */

#include "ui/scope_view.h"

#include <QBrush>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QResizeEvent>
#include <utility>

#include "app/scope_link.h"
#include "ui/channel_colors.h"
#include "ui/graticule.h"
#include "ui/unit_format.h"

namespace gui {

namespace {

/// Space around the screen for labels, in pixels.
constexpr int MARGIN_SIDE = 28;
constexpr int MARGIN_TOP = 24;
constexpr int MARGIN_BOTTOM = 44;
/// Smallest useful size of the widget, in pixels.
constexpr int MIN_WIDTH = 400;
constexpr int MIN_HEIGHT = 300;
/// Size of the trigger marks, in pixels.
constexpr int MARK = 7;

}  // namespace

/**
 * @brief Starts the refresh timer.
 *
 * @details
 * The timer belongs to the GUI thread (it is a member of a widget created
 * there), so poll_frame() always runs on the GUI thread: the reader side
 * of the link.  Qt::WA_OpaquePaintEvent tells Qt that paintEvent() covers
 * the whole widget, so it does not clear it first.
 *
 * @param link    Link with the instrument thread.
 * @param parent  Qt parent.
 */
scope_view::scope_view(std::shared_ptr<app::scope_link> link, QWidget* parent)
    : QWidget(parent),
      link_(std::move(link)),
      second_start_(std::chrono::steady_clock::now()) {
  setMinimumSize(MIN_WIDTH, MIN_HEIGHT);
  setAttribute(Qt::WA_OpaquePaintEvent);
  connect(&timer_, &QTimer::timeout, this, &scope_view::poll_frame);
  timer_.start(REFRESH_PERIOD);
}

/**
 * @brief Keeps the settings for the mapping and repaints.
 * @param settings  The settings the panel applied.
 */
void scope_view::set_display_settings(
    const instruments::scope_settings& settings) {
  settings_ = settings;
  update();
}

/**
 * @brief Takes a new frame from the link, if any, and schedules a repaint.
 *
 * @details
 * update() only queues a paint event; Qt merges several into one, so a
 * burst of frames costs one repaint.  The frames received are counted per
 * second of wall clock and shown on screen (NFR-3 asks for at least 20).
 */
void scope_view::poll_frame() {
  if (link_ && link_->update_frame()) {
    has_frame_ = true;
    ++frames_this_second_;
    update();
  }
  const auto now = std::chrono::steady_clock::now();
  if (now - second_start_ >= std::chrono::seconds(1)) {
    frames_per_second_ = frames_this_second_;
    frames_this_second_ = 0;
    second_start_ = now;
  }
}

/**
 * @brief Reports the new screen width as P.
 * @param event  Resize event.
 */
void scope_view::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  emit width_changed(screen_area().width());
}

/**
 * @brief Screen rectangle: the widget minus the label margins.
 * @return The rectangle where the 10 x 8 graticule goes.
 */
QRect scope_view::screen_area() const noexcept {
  return rect().adjusted(MARGIN_SIDE, MARGIN_TOP, -MARGIN_SIDE, -MARGIN_BOTTOM);
}

/**
 * @brief x = left + (t - t_left) / S * W.
 *
 * @details
 * S = 10 * s/div is the time span of the screen and t_left =
 * horizontal_position - trigger_position * S its left edge, both in
 * seconds from the frame's reference: the same geometry the instrument
 * uses, so t = 0 falls at trigger_position of the width.
 *
 * @param t     Seconds from the reference instant.
 * @param area  Screen rectangle.
 * @return The x coordinate, in pixels.
 */
double scope_view::x_of(double t, const QRect& area) const noexcept {
  const double span = static_cast<double>(instruments::HORIZONTAL_DIVISIONS) *
                      settings_.seconds_per_division;
  const double left =
      settings_.horizontal_position - settings_.trigger_position * span;
  return area.left() + (t - left) / span * area.width();
}

/**
 * @brief y = centre - (v / (FS/div) + vertical_position) * H / 8.
 *
 * @details
 * v / (FS/div) is the value in divisions; adding vertical_position moves
 * the trace up by that many divisions; one division is H / 8 pixels, and
 * screen y grows downwards, hence the minus sign.
 *
 * @param v     Value in FS.
 * @param c     Channel index (its own scale and position).
 * @param area  Screen rectangle.
 * @return The y coordinate, in pixels.
 */
double scope_view::y_of(float v, std::size_t c,
                        const QRect& area) const noexcept {
  const double divisions =
      v / settings_.fs_per_division[c] + settings_.vertical_position[c];
  const double pixels_per_division =
      static_cast<double>(area.height()) /
      static_cast<double>(instruments::VERTICAL_DIVISIONS);
  return area.center().y() + 0.5 - divisions * pixels_per_division;
}

/**
 * @brief Paints background, graticule, traces, trigger marks and labels.
 * @param event  Paint event (unused: the whole widget is repainted).
 */
void scope_view::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.fillRect(rect(), background_color());
  const QRect area = screen_area();
  if (area.width() <= 0 || area.height() <= 0) {
    return;
  }
  draw_graticule(painter, area,
                 static_cast<int>(instruments::HORIZONTAL_DIVISIONS),
                 static_cast<int>(instruments::VERTICAL_DIVISIONS));
  if (has_frame_ && link_) {
    painter.save();
    painter.setClipRect(area);  // traces never leave the screen
    painter.setRenderHint(QPainter::Antialiasing, true);
    for (std::size_t c = 0; c < instruments::CHANNEL_COUNT; ++c) {
      draw_trace(painter, c, area);
    }
    painter.restore();
  }
  draw_trigger(painter, area);
  draw_labels(painter, area);
}

/**
 * @brief Polyline of one channel.
 *
 * @details
 * Each vertex (time, value) of the frame becomes one point; the frame
 * already has about one or two vertices per pixel (min/max or
 * interpolated), so drawing them all is cheap.  The QPolygonF member keeps
 * its memory between paints.  A hidden channel or an empty trace draws
 * nothing.
 *
 * @param painter  Painter of the widget.
 * @param c        Channel index.
 * @param area     Screen rectangle.
 */
void scope_view::draw_trace(QPainter& painter, std::size_t c,
                            const QRect& area) {
  const auto& trace = link_->frame().traces[c];
  if (!settings_.visible[c] || trace.empty()) {
    return;
  }
  polyline_.resize(static_cast<qsizetype>(trace.size()));
  for (std::size_t k = 0; k < trace.size(); ++k) {
    polyline_[static_cast<qsizetype>(k)] =
        QPointF(x_of(trace[k].time, area), y_of(trace[k].value, c, area));
  }
  QPen pen(channel_color(static_cast<instruments::channel>(c)));
  pen.setWidthF(1.5);
  painter.setPen(pen);
  painter.drawPolyline(polyline_);
}

/**
 * @brief Marks of the trigger: instant on the top edge, level on the left.
 *
 * @details
 * The instant is a small triangle at x_of(0), where the reference sits,
 * filled when the frame is triggered and hollow when it is not.  The level
 * is a triangle on the left edge at the height of the level on the source
 * channel's scale, in that channel's colour.
 *
 * @param painter  Painter of the widget.
 * @param area     Screen rectangle.
 */
void scope_view::draw_trigger(QPainter& painter, const QRect& area) const {
  const bool triggered = has_frame_ && link_ && link_->frame().triggered;
  const double x = x_of(0.0, area);
  if (x >= area.left() && x <= area.right()) {
    const QPointF top[3] = {QPointF(x - MARK, area.top() - MARK),
                            QPointF(x + MARK, area.top() - MARK),
                            QPointF(x, area.top())};
    painter.setPen(text_color());
    painter.setBrush(triggered ? QBrush(text_color()) : QBrush());
    painter.drawPolygon(top, 3);
  }
  if (settings_.trigger_mode != instruments::scope_trigger_mode::off) {
    const auto source = settings_.trigger.source;
    const double y =
        y_of(settings_.trigger.level, instruments::index(source), area);
    if (y >= area.top() && y <= area.bottom()) {
      const QPointF left[3] = {QPointF(area.left() - MARK, y - MARK),
                               QPointF(area.left() - MARK, y + MARK),
                               QPointF(area.left(), y)};
      painter.setPen(channel_color(source));
      painter.setBrush(QBrush(channel_color(source)));
      painter.drawPolygon(left, 3);
    }
  }
  painter.setBrush(QBrush());
}

/**
 * @brief Scales under the screen, trigger state and refresh rate above.
 * @param painter  Painter of the widget.
 * @param area     Screen rectangle.
 */
void scope_view::draw_labels(QPainter& painter, const QRect& area) const {
  const QRect top(area.left(), 0, area.width(), MARGIN_TOP - MARK);
  painter.setPen(text_color());
  QString state = tr("Osciloscopio");
  if (!settings_.running) {
    state += tr("  |  Detenido");
  } else if (has_frame_ && link_) {
    state += link_->frame().triggered ? tr("  |  Disparado")
                                      : tr("  |  Sin disparo");
  }
  painter.drawText(top, Qt::AlignLeft | Qt::AlignVCenter, state);
  painter.drawText(top, Qt::AlignRight | Qt::AlignVCenter,
                   tr("%1 cuadros/s").arg(frames_per_second_));

  const QRect line(area.left(), area.bottom() + 4, area.width(), 18);
  painter.drawText(
      line, Qt::AlignRight | Qt::AlignVCenter,
      tr("%1/div").arg(format_seconds(settings_.seconds_per_division)));
  for (std::size_t c = 0; c < instruments::CHANNEL_COUNT; ++c) {
    if (!settings_.visible[c]) {
      continue;
    }
    painter.setPen(channel_color(static_cast<instruments::channel>(c)));
    const QString text =
        tr("%1: %2/div")
            .arg(c == 0 ? QStringLiteral("A") : QStringLiteral("B"))
            .arg(format_full_scale(settings_.fs_per_division[c]));
    painter.drawText(line.adjusted(static_cast<int>(c) * 150, 0, 0, 0),
                     Qt::AlignLeft | Qt::AlignVCenter, text);
  }
  draw_channel_legend(painter, line.translated(0, 20));
}

}  // namespace gui
