/* Panel del osciloscopio: reúne la pantalla y, más adelante, sus
 * controles; guarda la configuración que eligió el usuario y la envía al
 * hilo de los instrumentos por el enlace.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Una sola dueña de la configuración en la GUI: la pantalla la
 * usa para dibujar y el enlace la lleva al osciloscopio (M1-07, M1-08). *
 * Modificación: controles del osciloscopio y respuesta de la autoescala.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Todas las funciones de FR-4 a FR-9 se operan desde el panel
 * (M1-08).
 */

/**
 * @file scope_panel.h
 * @brief The oscilloscope's tab: display plus its settings.
 */

#ifndef UI_SCOPE_PANEL_H
#define UI_SCOPE_PANEL_H

#include <QTimer>
#include <QWidget>
#include <memory>

#include "instruments/oscilloscope.h"

namespace app {
class scope_link;
}

namespace gui {

class scope_controls;
class scope_view;

/**
 * @class scope_panel
 * @brief Owns the GUI copy of the oscilloscope settings and keeps the
 *        display and the instrument in step with it.
 *
 * @details
 * apply() is the single entry point for a change of settings, whoever
 * makes it (a resize of the display, a control, an autoscale proposal):
 * it stores the settings, gives them to the display for drawing, and
 * sends them to the instrument thread through app::scope_link.  So the
 * display and the instrument never disagree for longer than one frame.
 *
 * @verbatim
 *   scope_controls --settings_changed--> apply() --> scope_view (drawing)
 *                                                \-> link->request_settings
 *   scope_view --width_changed (P)-----> apply()
 *   "Autoescala" --> link->request_autoscale()
 *        ... proposal_timer_ --> link->take_autoscale() --> apply()
 *                                                     \--> controls shown
 *   "Rearmar" ----> link->request_rearm()
 * @endverbatim
 */
class scope_panel final : public QWidget {
 public:
  /**
   * @param link    Link with the instrument thread.
   * @param parent  Qt parent.
   */
  explicit scope_panel(std::shared_ptr<app::scope_link> link,
                       QWidget* parent = nullptr);

  /// @brief The settings in use.
  [[nodiscard]] const instruments::scope_settings& settings() const noexcept {
    return settings_;
  }

  /**
   * @brief Uses @p settings from now on, on screen and in the instrument.
   * @param settings  New settings.
   */
  void apply(const instruments::scope_settings& settings);

 private:
  /// Applies an autoscale proposal when one arrives from the link.
  void poll_autoscale();

  std::shared_ptr<app::scope_link> link_;
  instruments::scope_settings settings_;
  scope_view* view_ = nullptr;          ///< Owned by Qt (child widget).
  scope_controls* controls_ = nullptr;  ///< Owned by Qt (child widget).
  /// Checks for autoscale proposals.
  QTimer proposal_timer_;
};

}  // namespace gui

#endif  // UI_SCOPE_PANEL_H
