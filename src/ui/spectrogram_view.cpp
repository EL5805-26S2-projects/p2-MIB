/* Pantalla del espectrograma: A arriba y B abajo, con el mismo eje de
 * tiempo.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-3, NFR-21), ver
 * include/ui/spectrogram_view.h.
 */

/**
 * @file spectrogram_view.cpp
 * @brief Implementation of the two-channel spectrogram display.
 */

#include "ui/spectrogram_view.h"

#include <QColor>
#include <QPainter>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "app/frequency_navigation.h"
#include "dsp/frequency_grid.h"
#include "ui/channel_colors.h"
#include "ui/graticule.h"
#include "ui/unit_format.h"

namespace gui {

namespace {

/// Time divisions of the shared horizontal axis.
constexpr int TIME_DIVISIONS = 10;
/// Frequency labels every this many divisions.
constexpr int LABEL_EVERY = 5;
/// Smallest useful size of the widget, in pixels.
constexpr int MIN_WIDTH = 400;
constexpr int MIN_HEIGHT = 300;

/// Frequency axis of @p settings, made valid for F_s.
dsp::frequency_view view_of(const instruments::spectrogram_settings& settings,
                            double sample_rate) {
  dsp::frequency_view view;
  view.width = settings.width;
  view.low_frequency = settings.low_frequency;
  view.high_frequency = settings.high_frequency;
  view.axis = settings.axis;
  return dsp::sanitize(view, sample_rate);
}

}  // namespace

spectrogram_view::spectrogram_view(
    std::shared_ptr<app::spectrogram_link> link, double sample_rate,
    QWidget* parent, std::shared_ptr<const spectrogram_color_map> color_map)
    : QWidget(parent),
      link_(std::move(link)),
      color_map_(color_map ? std::move(color_map)
                           : std::make_shared<viridis_color_map>()),
      sample_rate_(sample_rate),
      second_start_(std::chrono::steady_clock::now()) {
  setMinimumSize(MIN_WIDTH, MIN_HEIGHT);
  setAttribute(Qt::WA_OpaquePaintEvent);
  // FR-18: both channels are shown unless the controls of #42 hide one.
  settings_.visible = {true, true};
  connect(&timer_, &QTimer::timeout, this, &spectrogram_view::poll_frame);
  timer_.start(REFRESH_PERIOD);
}

void spectrogram_view::set_color_scale(double upper_dbfs, double range_db) {
  color_upper_dbfs_ = std::isfinite(upper_dbfs) ? upper_dbfs : 0.0;
  color_range_db_ = std::clamp(std::isfinite(range_db) ? range_db : 80.0,
                               spectrogram_scale_bar::MIN_RANGE_DB,
                               spectrogram_scale_bar::MAX_RANGE_DB);
  images_dirty_ = true;
  update();
}

void spectrogram_view::set_running(bool running) {
  running_ = running;
}

void spectrogram_view::apply(const instruments::spectrogram_settings& settings,
                             const app::spectrogram_display& display) {
  settings_ = settings;
  display_ = app::sanitize(display);
  images_dirty_ = true;
  if (link_) {
    link_->request_settings({settings_, display_});
  }
  update();
}

const app::spectrogram_frame* spectrogram_view::frame() const noexcept {
  return has_frame_ && link_ ? &link_->frame() : nullptr;
}

/**
 * @brief Takes a new image from the link, if any, and schedules a repaint.
 * @details
 * Images are counted per second of wall clock and shown on screen, as the
 * analyzer does with its frames.
 */
void spectrogram_view::poll_frame() {
  if (!running_) {
    return;
  }
  if (link_ && link_->update_frame()) {
    has_frame_ = true;
    images_dirty_ = true;
    ++frames_this_second_;
    update();
  }
  const auto now = std::chrono::steady_clock::now();
  if (now - second_start_ >= std::chrono::seconds(1)) {
    frames_per_second_ = frames_this_second_;
    frames_this_second_ = 0;
    second_start_ = now;
    update();
  }
}

void spectrogram_view::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  update_shape();
}

/**
 * @brief Makes P the panel height and the time pixels the screen width.
 *
 * The instrument needs one frequency point per panel pixel and the reducer
 * one time bin per screen column.  Both are sent through the link; the
 * worker reconfigures the instrument only if P or the frequency axis
 * changed, so a mere resize does not rebuild the FFTW plans.
 */
void spectrogram_view::update_shape() {
  const QRect screen = screen_area();
  const QRect top = panel_area(instruments::channel::a);
  if (screen.width() <= 0 || top.height() <= 0) {
    return;
  }
  instruments::spectrogram_settings settings = settings_;
  settings.width = static_cast<std::size_t>(std::max(top.height(), 2));
  app::spectrogram_display display = display_;
  display.time_bins = static_cast<std::size_t>(std::max(screen.width(), 1));
  apply(settings, display);
}

QRect spectrogram_view::screen_area() const noexcept {
  return rect().adjusted(MARGIN_LEFT, MARGIN_TOP, -MARGIN_RIGHT,
                         -MARGIN_BOTTOM);
}

QRect spectrogram_view::panel_area(instruments::channel c) const noexcept {
  const QRect screen = screen_area();
  const int available = std::max(screen.height() - PANEL_GAP, 0);
  const int top_height = (available + 1) / 2;
  if (c == instruments::channel::a) {
    return QRect(screen.left(), screen.top(), screen.width(), top_height);
  }
  return QRect(screen.left(), screen.top() + top_height + PANEL_GAP,
               screen.width(), available - top_height);
}

void spectrogram_view::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.fillRect(rect(), background_color());
  const QRect screen = screen_area();
  if (screen.width() <= 0 || screen.height() <= 0) {
    return;
  }
  const QRect top = panel_area(instruments::channel::a);
  const QRect bottom = panel_area(instruments::channel::b);
  if (images_dirty_) {
    rebuild_images();
  }
  draw_image(painter, top, instruments::channel::a);
  draw_image(painter, bottom, instruments::channel::b);
  draw_graticule(painter, top, TIME_DIVISIONS, app::FREQUENCY_DIVISIONS);
  draw_graticule(painter, bottom, TIME_DIVISIONS, app::FREQUENCY_DIVISIONS);
  draw_labels(painter);
  scale_bar_.draw(painter,
                  QRect(width() - MARGIN_RIGHT + 8, top.top(), 58,
                        std::max(top.height(), bottom.height())),
                  *color_map_, color_upper_dbfs_, color_range_db_);
}

/**
 * @brief Rebuilds both images from the frame on the link.
 *
 * @details
 * Image row 0 is the highest frequency, as on a bench spectrogram, and
 * column i is time pixel i (oldest first). Magnitudes become dBFS and are
 * mapped through the injected color map.
 */
void spectrogram_view::rebuild_images() {
  for (QImage& image : images_) {
    image = QImage();
  }
  images_dirty_ = false;
  const app::spectrogram_frame* current = frame();
  if (!current || current->time_bins == 0 || current->frequency_points == 0) {
    return;
  }
  const int width = static_cast<int>(current->time_bins);
  const int height = static_cast<int>(current->frequency_points);
  const std::size_t expected = current->time_bins * current->frequency_points;

  for (std::size_t ch = 0; ch < instruments::CHANNEL_COUNT; ++ch) {
    const std::vector<float>& values = current->magnitudes[ch];
    if (values.size() != expected) {
      continue;  // Hidden channel, or a frame still being filled.
    }
    QImage image(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height; ++y) {
      const std::size_t frequency =
          static_cast<std::size_t>(height - 1 - y);  // high at the top
      QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
      for (int x = 0; x < width; ++x) {
        const float value =
            values[static_cast<std::size_t>(x) * current->frequency_points +
                   frequency];
        const double dbfs = magnitude_to_dbfs(value);
        const rgb_color color = color_map_->color_at(
            dbfs_position(dbfs, color_upper_dbfs_, color_range_db_));
        line[x] = qRgb(color.red, color.green, color.blue);
      }
    }
    images_[ch] = std::move(image);
  }
}

void spectrogram_view::draw_image(QPainter& painter, const QRect& area,
                                  instruments::channel c) {
  const QImage& image = images_[static_cast<std::size_t>(c)];
  if (image.isNull() || area.width() <= 0 || area.height() <= 0) {
    return;
  }
  painter.save();
  painter.setClipRect(area);
  painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
  painter.drawImage(area, image);
  painter.restore();
}

/**
 * @brief Labels: title and rate above, frequencies left, time axis below.
 * @details
 * Both panels share MARGIN_LEFT and their width, so a vertical line is the
 * same instant in A and B; the time labels below B therefore describe both.
 */
void spectrogram_view::draw_labels(QPainter& painter) const {
  const QRect screen = screen_area();
  const QRect top = panel_area(instruments::channel::a);
  const QRect bottom = panel_area(instruments::channel::b);
  painter.setPen(text_color());

  const QRect title(screen.left(), 0, screen.width(), MARGIN_TOP - 4);
  QString text = tr("Espectrograma  |  A arriba, B abajo  |  %1 s")
                     .arg(display_.visible_seconds, 0, 'g', 3);
  if (!frame()) {
    text += tr("  |  Esperando señal");
  }
  painter.drawText(title, Qt::AlignLeft | Qt::AlignVCenter, text);
  painter.drawText(title, Qt::AlignRight | Qt::AlignVCenter,
                   tr("%1 imágenes/s").arg(frames_per_second_));

  // Frequency labels, shared by both panels: high above, low below.
  const dsp::frequency_view view = view_of(settings_, sample_rate_);
  const auto label_frequencies = [&](const QRect& panel) {
    const QRect high(0, panel.top() - 8, MARGIN_LEFT - 4, 16);
    painter.drawText(high, Qt::AlignRight | Qt::AlignVCenter,
                     format_hertz(view.high_frequency));
    const QRect low(0, panel.bottom() - 15, MARGIN_LEFT - 4, 16);
    painter.drawText(low, Qt::AlignRight | Qt::AlignVCenter,
                     format_hertz(view.low_frequency));
  };
  label_frequencies(top);
  label_frequencies(bottom);

  // Channel tags on the panels, and the legend in the gap between them.
  painter.setPen(channel_color(instruments::channel::a));
  painter.drawText(top.adjusted(4, 2, -4, -2), Qt::AlignLeft | Qt::AlignTop,
                   tr("A"));
  painter.setPen(channel_color(instruments::channel::b));
  painter.drawText(bottom.adjusted(4, 2, -4, -2), Qt::AlignLeft | Qt::AlignTop,
                   tr("B"));
  draw_channel_legend(painter, QRect(screen.left(), top.bottom() + 2,
                                     screen.width(), PANEL_GAP - 4));

  // Shared time axis below the B panel.
  const QRect axis(screen.left(), screen.bottom() + 6, screen.width(), 18);
  const app::spectrogram_frame* current = frame();
  const double start = current ? current->start_time : 0.0;
  const double end = current && current->end_time > current->start_time
                         ? current->end_time
                         : display_.visible_seconds;
  for (int k = 0; k <= TIME_DIVISIONS; k += LABEL_EVERY) {
    const double fraction = static_cast<double>(k) / TIME_DIVISIONS;
    const int x = screen.left() +
                  static_cast<int>(std::lround(fraction * screen.width()));
    const double instant = start + fraction * (end - start);
    const QRect label(x - 50, axis.top(), 100, axis.height());
    painter.drawText(label, Qt::AlignCenter, format_seconds(instant));
  }
}

}  // namespace gui
