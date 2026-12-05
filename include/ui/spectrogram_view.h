/* Pantalla del espectrograma: A arriba y B abajo, con el mismo eje de
 * tiempo, sobre una imagen que se desplaza con la señal.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-3, NFR-21): dibujar la imagen ya
 * reducida por el hilo de los instrumentos (un máximo por píxel de tiempo),
 * con A y B sobre el mismo eje, y refrescarla al menos 20 veces por segundo.
 */

/**
 * Modificación: #41, escala dBFS configurable y mapa de color inyectable.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: FR-19 requiere rango de color configurable y barra dBFS.
 */

/**
 * @file spectrogram_view.h
 * @brief Display of the two-channel spectrogram.
 */

#ifndef UI_SPECTROGRAM_VIEW_H
#define UI_SPECTROGRAM_VIEW_H

#include <QImage>
#include <QRect>
#include <QTimer>
#include <QWidget>
#include <array>
#include <chrono>
#include <memory>

#include "app/spectrogram_link.h"
#include "instruments/instrument_types.h"
#include "instruments/spectrogram.h"
#include "ui/spectrogram_color_map.h"
#include "ui/spectrogram_scale_bar.h"

class QPainter;
class QPaintEvent;
class QResizeEvent;

namespace gui {

/**
 * @class spectrogram_view
 * @brief Draws the newest reduced spectrogram image with A above B.
 *
 * @details
 * A QTimer on the GUI thread fires every REFRESH_PERIOD (about 30 images
 * per second, above the 20 of FR-16) and asks the link for a new image;
 * only then does it repaint.  The image already has one maximum per time
 * pixel, so a sinusoid that lasted a single window stays visible even when
 * the instrument produced more columns than the screen has pixels.
 *
 * The visible time span is app::spectrogram_display::visible_seconds,
 * clamped to [1, 30] s (FR-16).  The instrument anchors the image to
 * absolute time and hands it over already reduced to the screen width, so
 * the image scrolls as new columns arrive.  Both channels share the time
 * axis: the same horizontal position is the same instant in A and B.
 *
 * The widget reports the height of each panel as the number of frequency
 * points (P) and the width of the screen as the number of time pixels,
 * through apply(), which is also the entry point for the controls of #42.
 */
class spectrogram_view final : public QWidget {
  Q_OBJECT

 public:
  /// Period of the refresh timer (about 30 images per second).
  static constexpr std::chrono::milliseconds REFRESH_PERIOD{33};
  /// Space for the frequency labels and the time/frequency frame.
  static constexpr int MARGIN_LEFT = 64;
  static constexpr int MARGIN_RIGHT = 68;
  static constexpr int MARGIN_TOP = 24;
  static constexpr int MARGIN_BOTTOM = 56;
  /// Vertical room between the A and B panels for the channel label.
  static constexpr int PANEL_GAP = 22;

  /**
   * @param link         Link with the instrument thread; images come from
   *                     it.
   * @param sample_rate  Sampling rate F_s, to place the frequency labels
   *                     within [0, F_s/2].
   * @param parent       Qt parent.
   */
  explicit spectrogram_view(
      std::shared_ptr<app::spectrogram_link> link, double sample_rate,
      QWidget* parent = nullptr,
      std::shared_ptr<const spectrogram_color_map> color_map = {});

  /**
   * @brief Stores the requested settings and sends them to the instrument
   *        thread.
   *
   * The display is made valid with app::sanitize().  Both A and B are
   * usually visible here (FR-18); the controls of #42 may change them.
   */
  void apply(const instruments::spectrogram_settings& settings,
             const app::spectrogram_display& display);

  /// Sets the color scale; range is clamped to 20..120 dB.
  void set_color_scale(double upper_dbfs, double range_db);

  /// Stops accepting new frames while preserving the current image.
  void set_running(bool running);

  [[nodiscard]] double color_upper_dbfs() const noexcept {
    return color_upper_dbfs_;
  }
  [[nodiscard]] double color_range_db() const noexcept {
    return color_range_db_;
  }

  /// @brief Settings last applied.
  [[nodiscard]] const instruments::spectrogram_settings& settings()
      const noexcept {
    return settings_;
  }

  /// @brief Display parameters last applied.
  [[nodiscard]] const app::spectrogram_display& display() const noexcept {
    return display_;
  }

  /// @brief The image on screen, or null before the first one.
  [[nodiscard]] const app::spectrogram_frame* frame() const noexcept;

 protected:
  void paintEvent(QPaintEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

 private:
  /// Polls the link for a new image and counts the displayed rate.
  void poll_frame();

  /// Rectangle occupied by both panels, without labels.
  [[nodiscard]] QRect screen_area() const noexcept;

  /// Screen rectangle of channel @p c: A on top, B below.
  [[nodiscard]] QRect panel_area(instruments::channel c) const noexcept;

  /// Adjusts P and the time pixels to the current size and sends them.
  void update_shape();

  /// Rebuilds the images of both channels from the current frame.
  void rebuild_images();

  /// Draws the image of @p c inside @p area.
  void draw_image(QPainter& painter, const QRect& area, instruments::channel c);

  /// Writes the title, the rate, the frequencies and the shared time axis.
  void draw_labels(QPainter& painter) const;

  std::shared_ptr<app::spectrogram_link> link_;
  std::shared_ptr<const spectrogram_color_map> color_map_;
  spectrogram_scale_bar scale_bar_;
  double color_upper_dbfs_ = 0.0;
  double color_range_db_ = 80.0;
  bool running_ = true;
  /// Sampling rate, kept to sanitize the frequency axis of the labels.
  double sample_rate_ = 0.0;
  instruments::spectrogram_settings settings_;
  app::spectrogram_display display_;
  QTimer timer_;
  /// One image per channel, rebuilt only when a new frame arrives.
  std::array<QImage, instruments::CHANNEL_COUNT> images_;
  /// Whether images_ must be rebuilt before the next paint.
  bool images_dirty_ = true;
  /// Whether an image has been received at all.
  bool has_frame_ = false;
  /// Images received in the current second, and the rate of the last one.
  int frames_this_second_ = 0;
  int frames_per_second_ = 0;
  std::chrono::steady_clock::time_point second_start_;
};

}  // namespace gui

#endif  // UI_SPECTROGRAM_VIEW_H
