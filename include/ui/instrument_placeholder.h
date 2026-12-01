/* Vista provisional de un instrumento: fondo, retícula, título y leyenda
 * de los canales A y B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Esqueleto de la ventana principal (M0-08); cada milestone de
 * instrumento reemplaza su vista por el widget que dibuja sus cuadros.
 *
 * Modificación: la retícula, la leyenda y los colores pasan a graticule.h.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Reutilizarlos en los widgets de los instrumentos sin
 * duplicar código (M1-07).
 */

/**
 * @file instrument_placeholder.h
 * @brief Placeholder display of one instrument.
 */

#ifndef UI_INSTRUMENT_PLACEHOLDER_H
#define UI_INSTRUMENT_PLACEHOLDER_H

#include <QString>
#include <QWidget>

class QPaintEvent;

namespace gui {

/**
 * @class instrument_placeholder
 * @brief Draws an empty screen with the graticule of an instrument and
 *        the colours of channels A and B.
 */
class instrument_placeholder final : public QWidget {
 public:
  /**
   * @param title                 Name of the instrument.
   * @param horizontal_divisions  Columns of the graticule.
   * @param vertical_divisions    Rows of the graticule.
   * @param parent                Qt parent.
   */
  instrument_placeholder(QString title, int horizontal_divisions,
                         int vertical_divisions, QWidget* parent = nullptr);

 protected:
  void paintEvent(QPaintEvent* event) override;

 private:
  QString title_;
  int horizontal_divisions_;
  int vertical_divisions_;
};

}  // namespace gui

#endif  // UI_INSTRUMENT_PLACEHOLDER_H