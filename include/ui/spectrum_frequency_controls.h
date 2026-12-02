/* Controles de la cantidad y de la vista de frecuencia del analizador: X,
 * Y, ambos o H, F1 y F2, eje lineal o logarítmico, y ampliar, reducir y
 * desplazar la vista.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28 (M2-07, FR-11, FR-12). H aparece deshabilitada hasta M3
 * (decisión 4, elegida por Isaac a partir de alternativas presentadas).
 */

/**
 * @file spectrum_frequency_controls.h
 * @brief Controls of the analyzer's quantity and frequency view.
 */

#ifndef UI_SPECTRUM_FREQUENCY_CONTROLS_H
#define UI_SPECTRUM_FREQUENCY_CONTROLS_H

#include <QGroupBox>

#include "instruments/spectrum_analyzer.h"

class QComboBox;
class QDoubleSpinBox;
class QPushButton;

namespace gui {

/**
 * @class spectrum_frequency_controls
 * @brief Edits the quantity and the view of a spectrum_settings, and asks
 *        for zoom and shifts.
 *
 * @details
 * Like gui::scope_controls: any change builds the settings from the
 * widgets and emits settings_changed(); set_settings() shows the settings
 * the panel applied (corrected by dsp::sanitize()) with the signals
 * blocked.  F1 and F2 are sent when the user finishes editing them
 * (Enter or leaving the box), not on every keystroke.  "Ampliar",
 * "Reducir" and the arrows only emit requests: the panel computes the new
 * view with app::zoom() and app::pan(), which know the limits.
 */
class spectrum_frequency_controls final : public QGroupBox {
  Q_OBJECT

 public:
  /**
   * @param sample_rate  F_s, for the range of F1 and F2.
   * @param parent       Qt parent.
   */
  explicit spectrum_frequency_controls(double sample_rate,
                                       QWidget* parent = nullptr);

  /// @brief Shows @p settings in the widgets without emitting signals.
  void set_settings(const instruments::spectrum_settings& settings);

 signals:
  /// @brief The user changed the quantity, F1, F2 or the axis.
  void settings_changed(const instruments::spectrum_settings& settings);
  /// @brief The user asked to multiply the span by @p factor.
  void zoom_requested(double factor);
  /// @brief The user asked to shift the view by @p divisions.
  void pan_requested(double divisions);

 private:
  /// Emits settings_changed() with the widgets' values.
  void notify();

  /// Last settings shown (keeps P and the trigger, which are not here).
  instruments::spectrum_settings shown_;

  QComboBox* quantity_ = nullptr;
  QDoubleSpinBox* low_ = nullptr;
  QDoubleSpinBox* high_ = nullptr;
  QComboBox* axis_ = nullptr;
  QPushButton* zoom_in_ = nullptr;
  QPushButton* zoom_out_ = nullptr;
  QPushButton* left_ = nullptr;
  QPushButton* right_ = nullptr;
};

}  // namespace gui

#endif  // UI_SPECTRUM_FREQUENCY_CONTROLS_H
