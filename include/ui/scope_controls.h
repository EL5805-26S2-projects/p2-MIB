/* Panel de controles del osciloscopio: canales visibles, escalas,
 * desplazamientos, marcha y detención, disparo y autoescala.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Operar desde la GUI todas las funciones de FR-4 a FR-9 con
 * las escalas exactas de la secuencia 1-2-5 (M1-08).
 *
 * Modificación: fuente, pendiente y nivel del disparo con
 * gui::trigger_condition_form.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04): el analizador necesita las mismas tres filas
 * (DRY).
 */

/**
 * @file scope_controls.h
 * @brief Widgets that edit the oscilloscope settings.
 */

#ifndef UI_SCOPE_CONTROLS_H
#define UI_SCOPE_CONTROLS_H

#include <QWidget>
#include <array>
#include <cstddef>
#include <memory>

#include "instruments/oscilloscope.h"
#include "ui/trigger_condition_form.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QPushButton;

namespace gui {

class scale_selector;

/**
 * @class scope_controls
 * @brief Edits a scope_settings and reports every change.
 *
 * @details
 * The controls hold no state of their own beyond their widgets: on any
 * change they build the settings from the widgets (current_settings())
 * and emit settings_changed().  set_settings() goes the other way (e.g.
 * after an autoscale) and blocks the widgets' signals while it updates
 * them (QSignalBlocker), so it does not echo a change back.
 *
 * Units shown to the user: scales with their prefix (1-2-5 lists),
 * vertical position in divisions, horizontal position in seconds, trigger
 * position in percent of the width, level in FS.
 */
class scope_controls final : public QWidget {
  Q_OBJECT

 public:
  /// @param parent  Qt parent.
  explicit scope_controls(QWidget* parent = nullptr);

  /**
   * @brief Shows @p settings in the widgets without emitting signals.
   * @param settings  Settings to show.
   */
  void set_settings(const instruments::scope_settings& settings);

  /// @brief Settings read from the widgets (width kept from the last
  ///        set_settings()).
  [[nodiscard]] instruments::scope_settings current_settings() const;

 signals:
  /// @brief The user changed something; @p settings are the new ones.
  void settings_changed(const instruments::scope_settings& settings);
  /// @brief The user pressed "Autoescala".
  void autoscale_requested();
  /// @brief The user pressed "Rearmar".
  void rearm_requested();

 private:
  /// Builds the widgets of one channel inside a group box.
  QGroupBox* make_channel_group(std::size_t c);
  /// Builds the horizontal and run/stop widgets.
  QGroupBox* make_horizontal_group();
  /// Builds the trigger widgets.
  QGroupBox* make_trigger_group();
  /// Emits settings_changed() with the widgets' settings.
  void notify();
  /// Adjusts steps and enabled states that depend on the settings.
  void refresh_dependent_widgets();

  /// Last settings given to set_settings() (keeps the width P).
  instruments::scope_settings shown_;

  std::array<QCheckBox*, instruments::CHANNEL_COUNT> visible_{};
  std::array<scale_selector*, instruments::CHANNEL_COUNT> vertical_scale_{};
  std::array<QDoubleSpinBox*, instruments::CHANNEL_COUNT> vertical_position_{};
  scale_selector* time_scale_ = nullptr;
  QDoubleSpinBox* horizontal_position_ = nullptr;
  QPushButton* run_stop_ = nullptr;
  QComboBox* trigger_mode_ = nullptr;
  /// Source, slope and level rows (shared with the analyzer).
  std::unique_ptr<trigger_condition_form> trigger_condition_;
  QDoubleSpinBox* trigger_position_ = nullptr;
  QPushButton* rearm_ = nullptr;
  QPushButton* autoscale_ = nullptr;
};

}  // namespace gui

#endif  // UI_SCOPE_CONTROLS_H
