/* Controles de configuración y presentación del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #42 (FR-16 a FR-20): editar las opciones del espectrograma
 * desde una interfaz separada de su dibujo y orquestación.
 */

#ifndef UI_SPECTROGRAM_CONTROLS_H
#define UI_SPECTROGRAM_CONTROLS_H

#include <QWidget>

#include "app/spectrogram_link.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

namespace gui {

/// Owns the widgets and emits user requests without accessing the instrument.
class spectrogram_controls final : public QWidget {
  Q_OBJECT

 public:
  explicit spectrogram_controls(QWidget* parent = nullptr);

  void set_settings(const instruments::spectrogram_settings& settings,
                    const app::spectrogram_display& display);
  void set_color_scale(double upper_dbfs, double range_db);
  void set_running(bool running);

 signals:
  void settings_changed(const instruments::spectrogram_settings& settings,
                        const app::spectrogram_display& display);
  void color_scale_changed(double upper_dbfs, double range_db);
  void running_changed(bool running);

 private:
  void update_hop_label();
  void notify_settings();
  void notify_color_scale();

  instruments::spectrogram_settings shown_settings_;
  app::spectrogram_display shown_display_;
  QCheckBox* channel_a_ = nullptr;
  QCheckBox* channel_b_ = nullptr;
  QDoubleSpinBox* window_ms_ = nullptr;
  QDoubleSpinBox* resolution_hz_ = nullptr;
  QDoubleSpinBox* overlap_percent_ = nullptr;
  QLabel* hop_ms_ = nullptr;
  QDoubleSpinBox* visible_seconds_ = nullptr;
  QComboBox* axis_ = nullptr;
  QDoubleSpinBox* upper_dbfs_ = nullptr;
  QDoubleSpinBox* range_db_ = nullptr;
  QPushButton* running_button_ = nullptr;
};

}  // namespace gui

#endif  // UI_SPECTROGRAM_CONTROLS_H
