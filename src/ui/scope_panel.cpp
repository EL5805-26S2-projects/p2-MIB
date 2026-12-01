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
 * @file scope_panel.cpp
 * @brief Implementation of the oscilloscope panel.
 */

#include "ui/scope_panel.h"

#include <QVBoxLayout>
#include <utility>

#include "app/scope_link.h"
#include "ui/scope_controls.h"
#include "ui/scope_view.h"

namespace gui {

namespace {

/// How often the panel looks for an autoscale proposal.
constexpr int PROPOSAL_PERIOD_MS = 50;

}  // namespace

/**
 * @brief Builds the display and the controls and connects them.
 *
 * @details
 * - The display reports the width of its screen area whenever it is
 *   resized (also when first shown); that width becomes P, so the
 *   instrument produces one point per pixel (FR-10).
 * - Every change in the controls goes through apply(), keeping the width
 *   chosen by the display (the controls do not know it).
 * - "Autoescala" and "Rearmar" become requests in the link; the
 *   instrument thread executes them.  The autoscale proposal comes back
 *   asynchronously: proposal_timer_ looks for it every 50 ms.
 *
 * @param link    Link with the instrument thread.
 * @param parent  Qt parent.
 */
scope_panel::scope_panel(std::shared_ptr<app::scope_link> link, QWidget* parent)
    : QWidget(parent), link_(std::move(link)) {
  view_ = new scope_view(link_, this);
  controls_ = new scope_controls(this);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(view_, 1);
  layout->addWidget(controls_);

  connect(view_, &scope_view::width_changed, this, [this](int width) {
    if (width <= 0) {
      return;
    }
    instruments::scope_settings s = settings_;
    s.width = static_cast<std::size_t>(width);
    apply(s);
  });
  connect(controls_, &scope_controls::settings_changed, this,
          [this](const instruments::scope_settings& from_controls) {
            instruments::scope_settings s = from_controls;
            s.width = settings_.width;  // the display decides P
            apply(s);
          });
  connect(controls_, &scope_controls::autoscale_requested, this, [this] {
    if (link_) {
      link_->request_autoscale();
    }
  });
  connect(controls_, &scope_controls::rearm_requested, this, [this] {
    if (link_) {
      link_->request_rearm();
    }
  });
  connect(&proposal_timer_, &QTimer::timeout, this,
          &scope_panel::poll_autoscale);
  proposal_timer_.start(PROPOSAL_PERIOD_MS);

  apply(settings_);
}

/**
 * @brief Applies the autoscale proposal, if it arrived.
 *
 * @details
 * The proposal keeps the panel's width (the instrument's copy may be
 * older), is applied like any other change, and is shown in the controls
 * so the user sees the scales chosen (FR-9).
 */
void scope_panel::poll_autoscale() {
  instruments::scope_settings proposal;
  if (!link_ || !link_->take_autoscale(proposal)) {
    return;
  }
  proposal.width = settings_.width;
  apply(proposal);
  controls_->set_settings(settings_);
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
