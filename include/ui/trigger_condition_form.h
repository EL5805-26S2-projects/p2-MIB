/* Filas de fuente, pendiente y nivel de un disparador, compartidas por los
 * controles del osciloscopio y del analizador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-8, FR-15). Ambos instrumentos editan el mismo
 * instruments::trigger_condition; Isaac eligió extraer estas filas de
 * gui::scope_controls en lugar de repetirlas en el analizador (DRY).
 */

/**
 * @file trigger_condition_form.h
 * @brief Source, slope and level rows of a trigger.
 */

#ifndef UI_TRIGGER_CONDITION_FORM_H
#define UI_TRIGGER_CONDITION_FORM_H

#include <functional>

#include "instruments/instrument_types.h"

class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QWidget;

namespace gui {

/**
 * @class trigger_condition_form
 * @brief Adds the rows "Fuente", "Pendiente" and "Nivel" to a form and
 *        edits an instruments::trigger_condition with them.
 *
 * @details
 * Not a widget of its own: it puts its three widgets in the caller's
 * QFormLayout, so each instrument keeps its group box and the order of
 * its rows (the mode above, the instrument's own rows below).  Qt owns
 * the widgets through @p parent.  Every change made by the user calls
 * @p on_change; set_condition() does not.
 *
 * Level in FS, from -1 to 1 with four decimals.
 */
class trigger_condition_form {
 public:
  /**
   * @param form       Form that receives the three rows.
   * @param parent     Qt parent of the widgets.
   * @param on_change  Called after any change made by the user.
   */
  trigger_condition_form(QFormLayout* form, QWidget* parent,
                         std::function<void()> on_change);

  /// @brief Shows @p condition without calling on_change.
  void set_condition(const instruments::trigger_condition& condition);

  /// @brief The condition read from the widgets.
  [[nodiscard]] instruments::trigger_condition condition() const;

  /// @brief Step of the level box, in FS.
  void set_level_step(double step);

 private:
  QComboBox* source_ = nullptr;
  QComboBox* slope_ = nullptr;
  QDoubleSpinBox* level_ = nullptr;
};

}  // namespace gui

#endif  // UI_TRIGGER_CONDITION_FORM_H
