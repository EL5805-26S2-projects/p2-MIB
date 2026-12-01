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
 * @file scope_view.h
 * @brief Widget that draws the oscilloscope's frames.
 */

#ifndef UI_SCOPE_VIEW_H
#define UI_SCOPE_VIEW_H

#include <QPolygonF>
#include <QRect>
#include <QTimer>
#include <QWidget>
#include <chrono>
#include <cstddef>
#include <memory>

#include "instruments/oscilloscope.h"

class QPainter;
class QPaintEvent;
class QResizeEvent;

namespace app {
class scope_link;
}

namespace gui {

/**
 * @class scope_view
 * @brief Draws the newest oscilloscope frame on a 10 x 8 graticule.
 *
 * @details
 * Refresh: a QTimer on the GUI thread fires every REFRESH_PERIOD (30 Hz,
 * above the 20 frames per second of NFR-3) and asks the link for a new
 * frame with app::scope_link::update_frame(); only when there is one it
 * schedules a repaint (update()).  The frame stays in the link's reader
 * slot, which only this thread touches, so paintEvent() reads it in place
 * without copying.
 *
 * Mapping, with S = 10 * s/div, t_left = horizontal_position -
 * trigger_position * S, and the screen area of W x H pixels:
 *
 *   x = left + (t - t_left) / S * W                   (time, s)
 *   y = centre - (v / (FS/div) + vertical_position) * H / 8   (value, FS)
 *
 * so the scales and positions chosen by the user apply even to a frame
 * computed before they changed (it is redrawn when the new one arrives).
 *
 * The instrument does not know the pixels: the widget reports the width
 * of its screen area as P through width_changed() whenever it is resized,
 * and the panel sends it in the settings (FR-10 asks for one vertex per
 * pixel).
 */
class scope_view final : public QWidget {
  Q_OBJECT

 public:
  /// Period of the refresh timer (about 30 frames per second).
  static constexpr std::chrono::milliseconds REFRESH_PERIOD{33};

  /**
   * @param link    Link with the instrument thread; frames come from it.
   * @param parent  Qt parent.
   */
  explicit scope_view(std::shared_ptr<app::scope_link> link,
                      QWidget* parent = nullptr);

  /**
   * @brief Settings used to draw: scales, positions, trigger marks.
   * @param settings  The settings the panel just applied.
   */
  void set_display_settings(const instruments::scope_settings& settings);

  /// @brief Width of the screen area in pixels: the P of the settings.
  [[nodiscard]] int screen_width() const noexcept {
    return screen_area().width();
  }

 signals:
  /**
   * @brief The screen area changed width; @p width is the new P.
   * @param width  Width in pixels.
   */
  void width_changed(int width);

 protected:
  void paintEvent(QPaintEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

 private:
  /// Polls the link for a new frame and counts the displayed rate.
  void poll_frame();

  /// Rectangle of the 10 x 8 screen inside the widget.
  [[nodiscard]] QRect screen_area() const noexcept;

  /// Pixel x of time @p t (seconds from the reference).
  [[nodiscard]] double x_of(double t, const QRect& area) const noexcept;

  /// Pixel y of value @p v (FS) on channel @p c.
  [[nodiscard]] double y_of(float v, std::size_t c,
                            const QRect& area) const noexcept;

  /// Draws the trace of channel @p c as a polyline clipped to the screen.
  void draw_trace(QPainter& painter, std::size_t c, const QRect& area);

  /// Draws the trigger instant and level marks.
  void draw_trigger(QPainter& painter, const QRect& area) const;

  /// Writes scales, trigger state and refresh rate around the screen.
  void draw_labels(QPainter& painter, const QRect& area) const;

  std::shared_ptr<app::scope_link> link_;
  instruments::scope_settings settings_;
  QTimer timer_;
  /// Points of the trace being drawn, reused between paints.
  QPolygonF polyline_;
  /// Whether a frame has been received at all.
  bool has_frame_ = false;
  /// Frames received in the current second, and the rate of the last one.
  int frames_this_second_ = 0;
  int frames_per_second_ = 0;
  std::chrono::steady_clock::time_point second_start_;
};

}  // namespace gui

#endif  // UI_SCOPE_VIEW_H
