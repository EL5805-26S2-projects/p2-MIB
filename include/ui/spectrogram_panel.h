/* Panel que coordina la vista y los controles del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #42 (FR-16 a FR-20): presentar los controles debajo de A y B
 * y conectarlos con la vista y el enlace existente.
 */

#ifndef UI_SPECTROGRAM_PANEL_H
#define UI_SPECTROGRAM_PANEL_H

#include <QWidget>
#include <memory>

#include "app/spectrogram_link.h"

namespace gui {

class spectrogram_controls;
class spectrogram_view;

/// Owns the spectrogram display and its controls, and applies their changes.
class spectrogram_panel final : public QWidget {
 public:
  spectrogram_panel(std::shared_ptr<app::spectrogram_link> link,
                    double sample_rate, QWidget* parent = nullptr);

 private:
  void apply(instruments::spectrogram_settings settings,
             app::spectrogram_display display);

  instruments::spectrogram_settings settings_;
  app::spectrogram_display display_;
  double sample_rate_ = 0.0;
  spectrogram_view* view_ = nullptr;
  spectrogram_controls* controls_ = nullptr;
};

}  // namespace gui

#endif  // UI_SPECTROGRAM_PANEL_H
