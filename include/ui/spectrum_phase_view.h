/* Gráfica de fase del analizador de espectro: eje angular lineal de -180°
 * a 180°, una curva por espectro con el color de su canal, y aviso cuando
 * la fase de X y Y requiere disparo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-14). Una clase propia para la fase, con las
 * reglas sin Qt en app::phase_display; comparte el eje de frecuencia y el
 * cuadro con gui::spectrum_view.
 *
 * Modificación: rango de la fase visible bajo el pico.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: la gráfica dibuja la fase dentro del rango elegido bajo el pico
 * de cada curva, ver app::phase_display.
 */

/**
 * @file spectrum_phase_view.h
 * @brief Phase graph of the spectrum analyzer.
 */

#ifndef UI_SPECTRUM_PHASE_VIEW_H
#define UI_SPECTRUM_PHASE_VIEW_H

#include <QPolygonF>
#include <QWidget>
#include <vector>

#include "app/magnitude_scale.h"
#include "app/phase_display.h"
#include "instruments/spectrum_analyzer.h"

class QPainter;
class QPaintEvent;

namespace gui {

class spectrum_view;

/**
 * @class spectrum_phase_view
 * @brief Draws the phase of the frame that gui::spectrum_view shows.
 *
 * @details
 * The frame is the one on the magnitude display (spectrum_view::frame()),
 * so both graphs always show the same frame; the panel repaints this one
 * on spectrum_view::frame_changed().  The horizontal mapping and margins
 * are those of the magnitude display, so a frequency sits at the same x in
 * both.  Vertically, app::phase_fraction() over 8 divisions of 45 degrees.
 *
 * What is drawn (FR-14):
 * - H: its phase, with or without trigger.
 * - X and Y: their phase only when the frame says it is valid (trigger
 *   active); otherwise the curves are hidden and a notice says that the
 *   phase needs the trigger.
 * - Each curve in its channel's colour, cut where the phase wraps and
 *   blanked where the magnitude is below the magnitude graph or more than
 *   the chosen range below the peak of its curve (app::phase_runs()).
 */
class spectrum_phase_view final : public QWidget {
 public:
  /**
   * @param magnitude  Display whose frame is drawn; must outlive this.
   * @param parent     Qt parent.
   */
  explicit spectrum_phase_view(const spectrum_view& magnitude,
                               QWidget* parent = nullptr);

  /// @brief View and quantity used to draw (the panel's settings).
  void set_display_settings(const instruments::spectrum_settings& settings);

  /// @brief Magnitude scale, whose bottom edge blanks the phase.
  void set_magnitude_scale(const app::magnitude_scale& scale);

  /// @brief Range below the peak of each curve whose phase is drawn, in dB.
  void set_phase_range(double range_db);

 protected:
  void paintEvent(QPaintEvent* event) override;

 private:
  /// Rectangle of the 10 x 8 screen inside the widget.
  [[nodiscard]] QRect screen_area() const noexcept;

  /// Draws the phase of @p points in the colour of @p c.
  void draw_phase(QPainter& painter,
                  const std::vector<instruments::spectrum_point>& points,
                  instruments::channel c, const QRect& area);

  /// Writes the title, the angles of the edges and the notice.
  void draw_labels(QPainter& painter, const QRect& area, bool shown) const;

  const spectrum_view& magnitude_;
  instruments::spectrum_settings settings_;
  app::magnitude_scale scale_;
  double range_db_ = app::DEFAULT_PHASE_RANGE_DB;
  /// Runs of the curve and its vertices, reused between paints.
  std::vector<app::phase_run> runs_;
  QPolygonF polyline_;
};

}  // namespace gui

#endif  // UI_SPECTRUM_PHASE_VIEW_H
