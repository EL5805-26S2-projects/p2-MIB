/* Barra gráfica de escala en dBFS para el espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #41 (FR-19): mostrar la correspondencia entre el mapa de
 * color perceptual y los niveles de la señal.
 */

#ifndef UI_SPECTROGRAM_SCALE_BAR_H
#define UI_SPECTROGRAM_SCALE_BAR_H

class QPainter;
class QRect;

namespace gui {

class spectrogram_color_map;

/// Draws an independent vertical color scale with dBFS endpoint labels.
class spectrogram_scale_bar final {
 public:
  static constexpr double MIN_RANGE_DB = 20.0;
  static constexpr double MAX_RANGE_DB = 120.0;

  void draw(QPainter& painter, const QRect& area,
            const spectrogram_color_map& color_map, double upper_dbfs,
            double range_db) const;
};

}  // namespace gui

#endif  // UI_SPECTROGRAM_SCALE_BAR_H
