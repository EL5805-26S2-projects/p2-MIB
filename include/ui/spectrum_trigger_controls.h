/* Controles del disparo del analizador de espectro: modo, fuente,
 * pendiente, nivel y rearme.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-15): operar el disparo del analizador desde
 * la GUI, con las filas de fuente, pendiente y nivel compartidas con el
 * osciloscopio (gui::trigger_condition_form).
 */

/**
 * @file spectrum_trigger_controls.h
 * @brief Widgets that edit the trigger of the spectrum analyzer.
 */

#ifndef UI_SPECTRUM_TRIGGER_CONTROLS_H
#define UI_SPECTRUM_TRIGGER_CONTROLS_H

#include <QGroupBox>
#include <memory>

#include "instruments/spectrum_analyzer.h"
#include "ui/trigger_condition_form.h"

class QComboBox;
class QPushButton;

namespace gui {

/**
 * @class spectrum_trigger_controls
 * @brief Edits the trigger mode and condition of a spectrum_settings and
 *        reports every change.
 *
 * @details
 * Like the other analyzer controls: no state beyond the widgets.  A change
 * emits trigger_changed() with the mode and condition read from the
 * widgets; set_settings() shows them without emitting.  "Rearmar" only
 * matters in single mode, so it is enabled only there.
 */
class spectrum_trigger_controls final : public QGroupBox {
  Q_OBJECT

 public:
  explicit spectrum_trigger_controls(QWidget* parent = nullptr);

  /// @brief Shows the trigger of @p settings without emitting signals.
  void set_settings(const instruments::spectrum_settings& settings);

 signals:
  /// @brief The user changed the mode or the condition.
  void trigger_changed(instruments::spectrum_trigger_mode mode,
                       const instruments::trigger_condition& condition);
  /// @brief The user pressed "Rearmar".
  void rearm_requested();

 private:
  /// Emits trigger_changed() with the widgets' values.
  void notify();
  /// Mode read from the widgets.
  [[nodiscard]] instruments::spectrum_trigger_mode mode() const;
  /// Enables "Rearmar" only in single mode.
  void refresh_enabled();

  QComboBox* mode_ = nullptr;
  std::unique_ptr<trigger_condition_form> condition_;
  QPushButton* rearm_ = nullptr;
};

}  // namespace gui

#endif  // UI_SPECTRUM_TRIGGER_CONTROLS_H
