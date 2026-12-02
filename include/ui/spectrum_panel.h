/* Panel del analizador de espectro: guarda la copia de la GUI de los
 * ajustes y de la escala de magnitud, y mantiene en acuerdo la pantalla,
 * los controles y el instrumento.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06). Sigue la estructura de gui::scope_panel (M1):
 * un único punto de entrada para cada cambio.
 */

/**
 * @file spectrum_panel.h
 * @brief The spectrum analyzer tab: display and controls.
 */

#ifndef UI_SPECTRUM_PANEL_H
#define UI_SPECTRUM_PANEL_H

#include <QWidget>
#include <memory>

#include "app/magnitude_scale.h"
#include "app/spectrum_link.h"
#include "instruments/spectrum_analyzer.h"

namespace gui {

class spectrum_view;
class spectrum_magnitude_controls;

/**
 * @class spectrum_panel
 * @brief Owns the GUI copy of the analyzer settings and of the magnitude
 *        scale, and keeps the display and the instrument in step.
 *
 * @details
 * apply() is the single entry point for a change of settings, whoever
 * makes it (for now, a resize of the display): it
 * makes the view valid with dsp::sanitize(), the same function the
 * instrument uses, stores the settings, shows them in the display, and
 * sends them to the instrument thread through the link.
 * The magnitude scale only changes how frames are drawn, so it stays in
 * the GUI; autoscale computes it from the frame on screen
 * (app::autoscale()).
 * @verbatim
 *   spectrum_view --width_changed (P)--> apply() --> spectrum_view
 *                                                 \-> link
 *   magnitude controls --scale_changed--> scale_ --> spectrum_view
 *   "Autoescala" --> app::autoscale(frame on screen) --> scale_, controls
 * @endverbatim
 */
class spectrum_panel final : public QWidget {
 public:
  /**
   * @param link         Link with the instrument thread.
   * @param sample_rate  F_s, for the limits of the view.
   * @param parent       Qt parent.
   */
  spectrum_panel(std::shared_ptr<app::spectrum_link> link, double sample_rate,
                 QWidget* parent = nullptr);

  /// @brief Uses @p settings from now on, on screen and in the instrument.
  void apply(instruments::spectrum_settings settings);

 private:
  /// Uses @p scale from now on, on screen and in the controls.
  void set_scale(const app::magnitude_scale& scale);

  std::shared_ptr<app::spectrum_link> link_;
  double sample_rate_;
  instruments::spectrum_settings settings_;
  app::magnitude_scale scale_;
  spectrum_view* view_ = nullptr;                     ///< Owned by Qt.
  spectrum_magnitude_controls* magnitude_ = nullptr;  ///< Owned by Qt.
};

}  // namespace gui

#endif  // UI_SPECTRUM_PANEL_H
