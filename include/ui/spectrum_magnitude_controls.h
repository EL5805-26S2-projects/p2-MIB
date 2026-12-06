/* Controles de la escala de magnitud del analizador: dB o lineal, nivel de
 * referencia y dB/div en secuencia 1-2-5, borde superior en lineal, y
 * autoescala.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06, FR-13). Separados de los controles de la vista
 * de frecuencia (#28) para que cada clase tenga una responsabilidad.
 *
 * Modificación: unidades de H.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-13): con la cantidad H la referencia y el
 * borde superior se rotulan como ganancia (dB y veces).
 *
 * Modificación: rango de la fase visible bajo el pico.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: el usuario elige entre 20, 40, 60 y 80 dB bajo el pico cuánto
 * de la fase se dibuja (40 dB por defecto), ver app::phase_display.
 */

/**
 * @file spectrum_magnitude_controls.h
 * @brief Controls of the analyzer's vertical scale.
 */

#ifndef UI_SPECTRUM_MAGNITUDE_CONTROLS_H
#define UI_SPECTRUM_MAGNITUDE_CONTROLS_H

#include <QGroupBox>

#include "app/magnitude_scale.h"
#include "instruments/spectrum_analyzer.h"

class QComboBox;
class QDoubleSpinBox;
class QPushButton;

namespace gui {

class scale_selector;

/**
 * @class spectrum_magnitude_controls
 * @brief Edits an app::magnitude_scale and reports every change.
 *
 * @details
 * Like gui::scope_controls: no state beyond the widgets.  Any change
 * builds the scale from the widgets and emits scale_changed();
 * set_scale() goes the other way (after an autoscale) with the widgets'
 * signals blocked, so it does not echo.  In dB the reference level and
 * dB/div are enabled; in linear scale, the upper edge.
 */
class spectrum_magnitude_controls final : public QGroupBox {
  Q_OBJECT

 public:
  explicit spectrum_magnitude_controls(QWidget* parent = nullptr);

  /// @brief Shows @p scale in the widgets without emitting signals.
  void set_scale(const app::magnitude_scale& scale);

  /// @brief The scale read from the widgets.
  [[nodiscard]] app::magnitude_scale current_scale() const;

  /// @brief Labels the reference and the upper edge in the units of
  ///        @p quantity: dBFS and FS, or dB and a gain factor for H.
  void set_quantity(instruments::spectrum_quantity quantity);

 signals:
  /// @brief The user changed the scale; @p scale is the new one.
  void scale_changed(const app::magnitude_scale& scale);
  /// @brief The user pressed "Autoescala".
  void autoscale_requested();
  /// @brief The user chose how far below the peak the phase is drawn.
  void phase_range_changed(double range_db);

 private:
  /// Emits scale_changed() with the widgets' scale.
  void notify();
  /// Enables the widgets of dB or of linear scale.
  void refresh_enabled();

  QComboBox* units_ = nullptr;
  QDoubleSpinBox* reference_ = nullptr;
  scale_selector* db_per_division_ = nullptr;
  QDoubleSpinBox* linear_top_ = nullptr;
  QPushButton* autoscale_ = nullptr;
  QComboBox* phase_range_ = nullptr;
};

}  // namespace gui

#endif  // UI_SPECTRUM_MAGNITUDE_CONTROLS_H
