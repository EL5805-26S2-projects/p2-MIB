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
 * @file scope_panel.cpp
 * @brief Implementation of the oscilloscope panel.
 */

#include "ui/scope_panel.h"

#include <QVBoxLayout>
#include <utility>

#include "app/scope_link.h"
#include "ui/scope_view.h"

namespace gui {

/**
 * @brief Builds the display and sends the initial settings.
 *
 * @details
 * The display reports the width of its screen area whenever it is
 * resized (also when it is shown for the first time); that width becomes
 * P in the settings, so the instrument produces one point per pixel
 * (FR-10).  Until then the default P of the settings is used.
 *
 * @param link    Link with the instrument thread.
 * @param parent  Qt parent.
 */
scope_panel::scope_panel(std::shared_ptr<app::scope_link> link, QWidget* parent)
    : QWidget(parent), link_(std::move(link)) {
  view_ = new scope_view(link_, this);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(view_, 1);

  connect(view_, &scope_view::width_changed, this, [this](int width) {
    if (width <= 0) {
      return;
    }
    instruments::scope_settings s = settings_;
    s.width = static_cast<std::size_t>(width);
    apply(s);
  });
  apply(settings_);
}

/**
 * @brief Stores, shows and sends the settings.
 *
 * @details
 * request_settings() only copies into the link's triple buffer, so this
 * never waits for the instrument thread.
 *
 * @param settings  New settings.
 */
void scope_panel::apply(const instruments::scope_settings& settings) {
  settings_ = settings;
  view_->set_display_settings(settings_);
  if (link_) {
    link_->request_settings(settings_);
  }
}

}  // namespace gui
