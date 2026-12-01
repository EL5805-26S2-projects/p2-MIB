/* Selector de escala 1-2-5: lista desplegable con los valores exactos de
 * una dsp::scale_sequence, mostrados con su unidad.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Las escalas deben seguir exactamente la secuencia 1-2-5
 * (FR-5); ofrecer solo sus valores lo garantiza.  El analizador lo
 * reutiliza para los dB/div (M1-08, M2-07).
 */

/**
 * @file scale_selector.cpp
 * @brief Implementation of the scale selector.
 */

#include "ui/scale_selector.h"

#include <QVariant>

namespace gui {

/**
 * @brief Fills the list with every value of the sequence.
 *
 * @details
 * The sequence must outlive the selector: the scale sequences of the
 * instruments are function-local statics (see instruments/scope_scales.h).
 *
 * @param scales  Values to offer.
 * @param format  Text of each value.
 * @param parent  Qt parent.
 */
scale_selector::scale_selector(const dsp::scale_sequence& scales,
                               const formatter& format, QWidget* parent)
    : QComboBox(parent), scales_(scales) {
  for (const double v : scales_.values()) {
    addItem(format(v), QVariant(v));
  }
}

/**
 * @brief Value stored in the selected item.
 * @return The exact 1-2-5 value.
 */
double scale_selector::value() const {
  return currentData().toDouble();
}

/**
 * @brief Selects the nearest listed value.
 *
 * @details
 * The index in the list is the index in the sequence, so
 * scale_sequence::nearest_index() gives it directly.
 *
 * @param value  Wanted value.
 */
void scale_selector::set_value(double value) {
  setCurrentIndex(static_cast<int>(scales_.nearest_index(value)));
}

}  // namespace gui
