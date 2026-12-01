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
 * @file scale_selector.h
 * @brief Drop-down list of the values of a 1-2-5 sequence.
 */

#ifndef UI_SCALE_SELECTOR_H
#define UI_SCALE_SELECTOR_H

#include <QComboBox>
#include <QString>
#include <functional>

#include "dsp/scale_sequence.h"

namespace gui {

/**
 * @class scale_selector
 * @brief A QComboBox whose items are exactly the values of a
 *        dsp::scale_sequence.
 *
 * @details
 * Each item shows a value formatted by the given function (e.g.
 * "500 µs/div") and stores the double itself as item data, so value()
 * returns the exact 1-2-5 number, never a value parsed back from text.
 * The user can only pick listed values, so FR-5's "exactly 1-2-5" holds by
 * construction.  Listen to QComboBox::currentIndexChanged for changes.
 */
class scale_selector final : public QComboBox {
 public:
  /// Turns a value into the text of its item.
  using formatter = std::function<QString(double)>;

  /**
   * @param scales  Values to offer, in increasing order.
   * @param format  Text of each value.
   * @param parent  Qt parent.
   */
  scale_selector(const dsp::scale_sequence& scales, const formatter& format,
                 QWidget* parent = nullptr);

  /// @brief The selected value.
  [[nodiscard]] double value() const;

  /**
   * @brief Selects the listed value nearest to @p value (on a log scale).
   * @param value  Wanted value.
   */
  void set_value(double value);

 private:
  const dsp::scale_sequence& scales_;
};

}  // namespace gui

#endif  // UI_SCALE_SELECTOR_H
