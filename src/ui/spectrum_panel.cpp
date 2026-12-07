/* Panel del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/ui/spectrum_panel.h.
 *
 * Modificación: controles de cantidad y vista de frecuencia.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28 (M2-07), ver include/ui/spectrum_panel.h.
 *
 * Modificación: gráfica de fase y controles de disparo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04), ver include/ui/spectrum_panel.h.
 *
 * Modificación: rango de la fase visible bajo el pico.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: el panel lleva el rango elegido en los controles de magnitud
 * a la gráfica de fase.
 */

/**
 * @file spectrum_panel.cpp
 * @brief Implementation of the spectrum analyzer tab.
 */

#include "ui/spectrum_panel.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <utility>

#include "app/frequency_navigation.h"
#include "dsp/frequency_grid.h"
#include "ui/spectrum_frequency_controls.h"
#include "ui/spectrum_magnitude_controls.h"
#include "ui/spectrum_phase_view.h"
#include "ui/spectrum_trigger_controls.h"
#include "ui/spectrum_view.h"

namespace gui {

namespace {

/// @p settings with the view fields of @p view.
instruments::spectrum_settings with_view(instruments::spectrum_settings s,
                                         const dsp::frequency_view& view) {
  s.width = view.width;
  s.low_frequency = view.low_frequency;
  s.high_frequency = view.high_frequency;
  s.axis = view.axis;
  return s;
}

}  // namespace

spectrum_panel::spectrum_panel(std::shared_ptr<app::spectrum_link> link,
                               double sample_rate, QWidget* parent)
    : QWidget(parent), link_(std::move(link)), sample_rate_(sample_rate) {
  view_ = new spectrum_view(link_, this);
  phase_ = new spectrum_phase_view(*view_, this);
  magnitude_ = new spectrum_magnitude_controls(this);
  frequency_ = new spectrum_frequency_controls(sample_rate_, this);
  trigger_ = new spectrum_trigger_controls(this);

  auto* controls = new QHBoxLayout;
  controls->setContentsMargins(4, 4, 4, 4);
  controls->addWidget(frequency_);
  controls->addWidget(magnitude_);
  controls->addWidget(trigger_);
  controls->addStretch(1);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(view_, 3);
  layout->addWidget(phase_, 2);
  layout->addLayout(controls);

  connect(view_, &spectrum_view::width_changed, this, [this](int width) {
    if (width > 0) {
      instruments::spectrum_settings s = settings_;
      s.width = static_cast<std::size_t>(width);
      apply(s);
    }
  });
  connect(frequency_, &spectrum_frequency_controls::settings_changed, this,
          [this](const instruments::spectrum_settings& from_controls) {
            instruments::spectrum_settings s = from_controls;
            s.width = settings_.width;  // the display decides P
            apply(s);
          });
  connect(frequency_, &spectrum_frequency_controls::zoom_requested, this,
          [this](double factor) {
            apply(with_view(settings_, app::zoom(dsp::view_of(settings_),
                                                 factor, sample_rate_)));
          });
  connect(frequency_, &spectrum_frequency_controls::pan_requested, this,
          [this](double divisions) {
            apply(with_view(settings_, app::pan(dsp::view_of(settings_),
                                                divisions, sample_rate_)));
          });
  connect(magnitude_, &spectrum_magnitude_controls::scale_changed, this,
          [this](const app::magnitude_scale& scale) {
            scale_ = scale;
            view_->set_magnitude_scale(scale_);
            phase_->set_magnitude_scale(scale_);
          });
  connect(magnitude_, &spectrum_magnitude_controls::phase_range_changed, phase_,
          [this](double range_db) { phase_->set_phase_range(range_db); });
  connect(trigger_, &spectrum_trigger_controls::trigger_changed, this,
          [this](instruments::spectrum_trigger_mode mode,
                 const instruments::trigger_condition& condition) {
            instruments::spectrum_settings s = settings_;
            s.trigger_mode = mode;
            s.trigger = condition;
            apply(s);
          });
  connect(trigger_, &spectrum_trigger_controls::rearm_requested, this, [this] {
    if (link_) {
      link_->request_rearm();
    }
  });
  connect(view_, &spectrum_view::frame_changed, phase_,
          [this] { phase_->update(); });
  connect(magnitude_, &spectrum_magnitude_controls::autoscale_requested, this,
          [this] {
            if (const auto* frame = view_->frame()) {
              set_scale(app::autoscale(scale_, *frame));
            }
          });

  set_scale(scale_);
  apply(settings_);
}

/**
 * @brief Makes the view valid, stores, shows and sends the settings.
 * @details
 * dsp::sanitize() is the function the instrument applies too, so the
 * F1 and F2 shown are exactly those of the frames (FR-12: the view never
 * leaves the allowed limits).  request_settings() only copies into the
 * link's triple buffer, so this never waits for the instrument thread.
 */
void spectrum_panel::apply(instruments::spectrum_settings settings) {
  settings_ =
      with_view(settings, dsp::sanitize(dsp::view_of(settings), sample_rate_));
  view_->set_display_settings(settings_);
  phase_->set_display_settings(settings_);
  frequency_->set_settings(settings_);
  trigger_->set_settings(settings_);
  magnitude_->set_quantity(settings_.quantity);
  if (link_) {
    link_->request_settings(settings_);
  }
}

void spectrum_panel::set_scale(const app::magnitude_scale& scale) {
  scale_ = scale;
  view_->set_magnitude_scale(scale_);
  phase_->set_magnitude_scale(scale_);
  magnitude_->set_scale(scale_);
}

}  // namespace gui
