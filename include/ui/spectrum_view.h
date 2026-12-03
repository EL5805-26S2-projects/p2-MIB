/* Pantalla del analizador de espectro: dibuja la magnitud de X, Y o ambos
 * con el color de cada canal, sobre 10 x 10 divisiones, en dB o lineal.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06, FR-11, FR-13, NFR-3). Sigue la estructura de
 * gui::scope_view del osciloscopio (M1): temporizador de refresco, ancho
 * de la pantalla como P, y mapeo de la escala sin Qt en app::.
 *
 * Modificación: unidades de H, estado del disparo y aviso de cuadro nuevo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-13, FR-15): H se rotula como ganancia en dB o
 * en veces, el título indica si el cuadro fue disparado, y la gráfica de
 * fase comparte márgenes y se repinta con cada cuadro nuevo.
 */

/**
 * @file spectrum_view.h
 * @brief Display of the spectrum analyzer.
 */

#ifndef UI_SPECTRUM_VIEW_H
#define UI_SPECTRUM_VIEW_H

#include <QPolygonF>
#include <QRect>
#include <QTimer>
#include <QWidget>
#include <chrono>
#include <memory>
#include <vector>

#include "app/magnitude_scale.h"
#include "app/spectrum_link.h"
#include "instruments/spectrum_analyzer.h"

class QPainter;
class QPaintEvent;
class QResizeEvent;

namespace gui {

/**
 * @class spectrum_view
 * @brief Draws the newest analyzer frame on a 10 x 10 graticule.
 *
 * @details
 * Refresh: a QTimer on the GUI thread fires every REFRESH_PERIOD (30 Hz,
 * above the 10 frames per second of NFR-3) and asks the link for a new
 * frame with update_frame(); only then it repaints.  The frame stays in
 * the link's reader slot and is drawn in place.
 * Mapping, with the screen area of W x H pixels:
 *   x = left + app::frequency_fraction(f, view) * W   (uniform on the
 *       scale of the axis, FR-12)
 *   y = bottom - app::magnitude_fraction(m, scale) * H   (dB or linear,
 *       FR-13)
 * so a frame computed before the view or the scale changed is still drawn
 * where its frequencies and magnitudes belong.  X is drawn in channel A's
 * colour and Y in channel B's, as on the oscilloscope (FR-11).  The widget
 * reports the width of its screen area as P through width_changed().
 */
class spectrum_view final : public QWidget {
  Q_OBJECT

 public:
  /// Period of the refresh timer (about 30 frames per second).
  static constexpr std::chrono::milliseconds REFRESH_PERIOD{33};
  /// Space left and right of the screen for labels, in pixels; the phase
  /// graph uses the same, so both share the frequency axis.
  static constexpr int MARGIN_LEFT = 64;
  static constexpr int MARGIN_RIGHT = 28;

  /**
   * @param link    Link with the instrument thread; frames come from it.
   * @param parent  Qt parent.
   */
  explicit spectrum_view(std::shared_ptr<app::spectrum_link> link,
                         QWidget* parent = nullptr);

  /// @brief View and quantity used to draw (the panel's settings).
  void set_display_settings(const instruments::spectrum_settings& settings);

  /// @brief Vertical scale used to draw.
  void set_magnitude_scale(const app::magnitude_scale& scale);

  /// @brief The frame on screen, or null before the first one.
  [[nodiscard]] const instruments::spectrum_frame* frame() const noexcept;

 signals:
  /// @brief The screen area changed width; @p width is the new P.
  void width_changed(int width);
  /// @brief A new frame arrived from the link (the phase graph redraws).
  void frame_changed();

 protected:
  void paintEvent(QPaintEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

 private:
  /// Polls the link for a new frame and counts the displayed rate.
  void poll_frame();

  /// Rectangle of the 10 x 10 screen inside the widget.
  [[nodiscard]] QRect screen_area() const noexcept;

  /// Draws @p points as a polyline in the colour of @p c.
  void draw_spectrum(QPainter& painter,
                     const std::vector<instruments::spectrum_point>& points,
                     instruments::channel c, const QRect& area);

  /// Writes the quantity, rate, frequencies and magnitude scale.
  void draw_labels(QPainter& painter, const QRect& area) const;

  std::shared_ptr<app::spectrum_link> link_;
  instruments::spectrum_settings settings_;
  app::magnitude_scale scale_;
  QTimer timer_;
  /// Points of the spectrum being drawn, reused between paints.
  QPolygonF polyline_;
  /// Whether a frame has been received at all.
  bool has_frame_ = false;
  /// Frames received in the current second, and the rate of the last one.
  int frames_this_second_ = 0;
  int frames_per_second_ = 0;
  std::chrono::steady_clock::time_point second_start_;
};

}  // namespace gui

#endif  // UI_SPECTRUM_VIEW_H
