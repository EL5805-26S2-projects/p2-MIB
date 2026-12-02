/* Panel del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/ui/spectrum_panel.h.
 */

/**
 * @file spectrum_panel.cpp
 * @brief Implementation of the spectrum analyzer tab.
 */

#include "ui/spectrum_panel.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <utility>

#include "dsp/frequency_grid.h"
#include "ui/spectrum_magnitude_controls.h"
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
  magnitude_ = new spectrum_magnitude_controls(this);

  auto* controls = new QHBoxLayout;
  controls->setContentsMargins(4, 4, 4, 4);
  controls->addWidget(magnitude_);
  controls->addStretch(1);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(view_, 1);
  layout->addLayout(controls);

  connect(view_, &spectrum_view::width_changed, this, [this](int width) {
    if (width > 0) {
      instruments::spectrum_settings s = settings_;
      s.width = static_cast<std::size_t>(width);
      apply(s);
    }
  });
  connect(magnitude_, &spectrum_magnitude_controls::scale_changed, this,
          [this](const app::magnitude_scale& scale) {
            scale_ = scale;
            view_->set_magnitude_scale(scale_);
          });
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
 * view drawn is exactly that of the frames (FR-12).  request_settings() only copies into the
 * link's triple buffer, so this never waits for the instrument thread.
 */
void spectrum_panel::apply(instruments::spectrum_settings settings) {
  settings_ =
      with_view(settings, dsp::sanitize(dsp::view_of(settings), sample_rate_));
  view_->set_display_settings(settings_);
  if (link_) {
    link_->request_settings(settings_);
  }
}

void spectrum_panel::set_scale(const app::magnitude_scale& scale) {
  scale_ = scale;
  view_->set_magnitude_scale(scale_);
  magnitude_->set_scale(scale_);
}

}  // namespace gui
