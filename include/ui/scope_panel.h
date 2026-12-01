/* Panel del osciloscopio: reúne la pantalla y, más adelante, sus
 * controles; guarda la configuración que eligió el usuario y la envía al
 * hilo de los instrumentos por el enlace.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Una sola dueña de la configuración en la GUI: la pantalla la
 * usa para dibujar y el enlace la lleva al osciloscopio (M1-07, M1-08).
 */

/**
 * @file scope_panel.h
 * @brief The oscilloscope's tab: display plus its settings.
 */

#ifndef UI_SCOPE_PANEL_H
#define UI_SCOPE_PANEL_H

#include <QWidget>
#include <memory>

#include "instruments/oscilloscope.h"

namespace app {
class scope_link;
}

namespace gui {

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
  std::shared_ptr<app::scope_link> link_;
  instruments::scope_settings settings_;
  scope_view* view_ = nullptr;  ///< Owned by Qt (child widget).
};

}  // namespace gui

#endif  // UI_SCOPE_PANEL_H
