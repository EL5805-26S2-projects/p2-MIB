/* Pantalla del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/ui/spectrum_view.h.
 *
 * Modificación: unidades de H, estado del disparo y aviso de cuadro nuevo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-13, FR-15): H se rotula como ganancia en dB o
 * en veces, el título indica si el cuadro fue disparado, y la gráfica de
 * fase comparte márgenes y se repinta con cada cuadro nuevo.
 */

/**
 * @file spectrum_view.cpp
 * @brief Implementation of the spectrum analyzer display.
 */

#include "ui/spectrum_view.h"

#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QResizeEvent>
#include <cmath>
#include <string_view>
#include <utility>

#include "app/frequency_navigation.h"
#include "app/phase_display.h"
#include "dsp/frequency_grid.h"
#include "ui/channel_colors.h"
#include "ui/graticule.h"
#include "ui/unit_format.h"

namespace gui {

namespace {

/// Space above and below the screen for labels, in pixels (left and right
/// are spectrum_view::MARGIN_LEFT and MARGIN_RIGHT).
constexpr int MARGIN_TOP = 24;
constexpr int MARGIN_BOTTOM = 64;
/// Smallest useful size of the widget, in pixels.
constexpr int MIN_WIDTH = 400;
constexpr int MIN_HEIGHT = 300;
/// Frequency labels every this many divisions.
constexpr int LABEL_EVERY = 2;

/// Name of the quantity on screen.
QString quantity_name(instruments::spectrum_quantity q) {
  switch (q) {
    case instruments::spectrum_quantity::input:
      return QObject::tr("X(ω), canal A");
    case instruments::spectrum_quantity::output:
      return QObject::tr("Y(ω), canal B");
    case instruments::spectrum_quantity::both:
      return QObject::tr("X(ω) y Y(ω)");
    case instruments::spectrum_quantity::response:
      return QObject::tr("H(ω) = Y/X");
  }
  return {};
}

/// Unit of the magnitude of @p q in @p s, as text (FR-13).
QString unit_text(const app::magnitude_scale& s,
                  instruments::spectrum_quantity q) {
  const std::string_view unit = app::magnitude_unit(s.decibels, q);
  return QString::fromUtf8(unit.data(), static_cast<qsizetype>(unit.size()));
}

/// A magnitude as text: dBFS or FS for X and Y, dB or a gain for H.
QString magnitude_text(double value, const app::magnitude_scale& s,
                       instruments::spectrum_quantity q) {
  if (!s.decibels && q != instruments::spectrum_quantity::response) {
    return format_full_scale(value);
  }
  return QString::number(value, 'g', 4) + QLatin1Char(' ') + unit_text(s, q);
}

}  // namespace

spectrum_view::spectrum_view(std::shared_ptr<app::spectrum_link> link,
                             QWidget* parent)
    : QWidget(parent),
      link_(std::move(link)),
      second_start_(std::chrono::steady_clock::now()) {
  setMinimumSize(MIN_WIDTH, MIN_HEIGHT);
  setAttribute(Qt::WA_OpaquePaintEvent);
  connect(&timer_, &QTimer::timeout, this, &spectrum_view::poll_frame);
  timer_.start(REFRESH_PERIOD);
}

void spectrum_view::set_display_settings(
    const instruments::spectrum_settings& settings) {
  settings_ = settings;
  update();
}

void spectrum_view::set_magnitude_scale(const app::magnitude_scale& scale) {
  scale_ = scale;
  update();
}

const instruments::spectrum_frame* spectrum_view::frame() const noexcept {
  return has_frame_ && link_ ? &link_->frame() : nullptr;
}

/**
 * @brief Takes a new frame from the link, if any, and schedules a repaint.
 * @details
 * The frames received are counted per second of wall clock and shown on
 * screen (NFR-3 asks for at least 10).
 */
void spectrum_view::poll_frame() {
  if (link_ && link_->update_frame()) {
    has_frame_ = true;
    ++frames_this_second_;
    update();
    emit frame_changed();
  }
  const auto now = std::chrono::steady_clock::now();
  if (now - second_start_ >= std::chrono::seconds(1)) {
    frames_per_second_ = frames_this_second_;
    frames_this_second_ = 0;
    second_start_ = now;
    update();
  }
}

void spectrum_view::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  emit width_changed(screen_area().width());
}

QRect spectrum_view::screen_area() const noexcept {
  return rect().adjusted(MARGIN_LEFT, MARGIN_TOP, -MARGIN_RIGHT,
                         -MARGIN_BOTTOM);
}

void spectrum_view::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.fillRect(rect(), background_color());
  const QRect area = screen_area();
  if (area.width() <= 0 || area.height() <= 0) {
    return;
  }
  draw_graticule(painter, area, app::FREQUENCY_DIVISIONS,
                 app::SPECTRUM_DIVISIONS);
  if (const auto* f = frame()) {
    painter.save();
    painter.setClipRect(area);  // spectra never leave the screen
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (!f->output_points.empty()) {
      draw_spectrum(painter, f->points, instruments::channel::a, area);
      draw_spectrum(painter, f->output_points, instruments::channel::b, area);
    } else {
      draw_spectrum(painter, f->points,
                    settings_.quantity == instruments::spectrum_quantity::output
                        ? instruments::channel::b
                        : instruments::channel::a,
                    area);
    }
    painter.restore();
  }
  draw_labels(painter, area);
}

/**
 * @brief Polyline of one spectrum.
 * @details
 * One vertex per point of the frame, about one per pixel (P is the width
 * of the screen).  The QPolygonF member keeps its memory between paints.
 */
void spectrum_view::draw_spectrum(
    QPainter& painter, const std::vector<instruments::spectrum_point>& points,
    instruments::channel c, const QRect& area) {
  if (points.empty()) {
    return;
  }
  const dsp::frequency_view view = dsp::view_of(settings_);
  polyline_.resize(static_cast<qsizetype>(points.size()));
  for (std::size_t k = 0; k < points.size(); ++k) {
    const double x =
        area.left() +
        app::frequency_fraction(points[k].frequency, view) * area.width();
    const double y =
        area.bottom() + 1.0 -
        app::magnitude_fraction(points[k].magnitude, scale_) * area.height();
    polyline_[static_cast<qsizetype>(k)] = QPointF(x, y);
  }
  QPen pen(channel_color(c));
  pen.setWidthF(1.5);
  painter.setPen(pen);
  painter.drawPolyline(polyline_);
}

/**
 * @brief Labels: quantity and rate above, magnitudes on the left,
 *        frequencies and scale below.
 */
void spectrum_view::draw_labels(QPainter& painter, const QRect& area) const {
  painter.setPen(text_color());
  const QRect top(area.left(), 0, area.width(), MARGIN_TOP - 4);
  QString title =
      tr("Analizador de espectro  |  ") + quantity_name(settings_.quantity);
  if (!frame()) {
    title += tr("  |  Esperando señal");
  } else if (settings_.trigger_mode !=
             instruments::spectrum_trigger_mode::off) {
    title += frame()->triggered ? tr("  |  Disparado")
                                : tr("  |  Esperando disparo");
  }
  painter.drawText(top, Qt::AlignLeft | Qt::AlignVCenter, title);
  painter.drawText(top, Qt::AlignRight | Qt::AlignVCenter,
                   tr("%1 cuadros/s").arg(frames_per_second_));

  // Magnitude of the top and bottom edges, on the left.
  const double top_value =
      scale_.decibels ? scale_.reference_db : scale_.linear_top;
  const double bottom_value =
      scale_.decibels ? scale_.reference_db -
                            app::SPECTRUM_DIVISIONS * scale_.db_per_division
                      : 0.0;
  const QRect left_top(0, area.top() - 8, MARGIN_LEFT - 4, 16);
  painter.drawText(left_top, Qt::AlignRight | Qt::AlignVCenter,
                   magnitude_text(top_value, scale_, settings_.quantity));
  painter.drawText(left_top.translated(0, area.height()),
                   Qt::AlignRight | Qt::AlignVCenter,
                   magnitude_text(bottom_value, scale_, settings_.quantity));

  // Frequencies under every other vertical line (FR-12).
  const dsp::frequency_view view = dsp::view_of(settings_);
  for (int k = 0; k <= app::FREQUENCY_DIVISIONS; k += LABEL_EVERY) {
    const double fraction = static_cast<double>(k) / app::FREQUENCY_DIVISIONS;
    const int x =
        area.left() + static_cast<int>(std::lround(fraction * area.width()));
    const QRect label(x - 50, area.bottom() + 4, 100, 18);
    painter.drawText(label, Qt::AlignCenter,
                     format_hertz(app::frequency_at(fraction, view)));
  }

  // Scale and axis, then the legend.
  const QRect line(area.left(), area.bottom() + 24, area.width(), 18);
  const QString scale =
      scale_.decibels ? tr("Ref %1, %2 dB/div")
                            .arg(magnitude_text(scale_.reference_db, scale_,
                                                settings_.quantity))
                            .arg(scale_.db_per_division, 0, 'g', 3)
                      : tr("Tope %1, lineal")
                            .arg(magnitude_text(scale_.linear_top, scale_,
                                                settings_.quantity));
  const QString axis =
      settings_.axis == instruments::frequency_axis::logarithmic
          ? tr("eje logarítmico")
          : tr("eje lineal");
  painter.drawText(line, Qt::AlignRight | Qt::AlignVCenter,
                   scale + QStringLiteral("  |  ") + axis);
  draw_channel_legend(painter, line);
}

}  // namespace gui
