/* Orquestación del panel de controles y la vista del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #42 (FR-16 a FR-20), ver include/ui/spectrogram_panel.h.
 */

#include "ui/spectrogram_panel.h"

#include <QVBoxLayout>
#include <utility>

#include "dsp/frequency_grid.h"
#include "ui/spectrogram_controls.h"
#include "ui/spectrogram_view.h"

namespace gui {

spectrogram_panel::spectrogram_panel(
    std::shared_ptr<app::spectrogram_link> link, double sample_rate,
    QWidget* parent)
    : QWidget(parent), sample_rate_(sample_rate) {
  settings_.visible = {true, true};
  settings_.high_frequency = sample_rate / 2.0;
  view_ = new spectrogram_view(std::move(link), sample_rate, this);
  controls_ = new spectrogram_controls(this);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(view_, 1);
  layout->addWidget(controls_);

  connect(controls_, &spectrogram_controls::settings_changed, this,
          [this](const instruments::spectrogram_settings& settings,
                 const app::spectrogram_display& display) {
            apply(settings, display);
          });
  connect(controls_, &spectrogram_controls::color_scale_changed, this,
          [this](double upper_dbfs, double range_db) {
            view_->set_color_scale(upper_dbfs, range_db);
          });
  connect(controls_, &spectrogram_controls::running_changed, view_,
          &spectrogram_view::set_running);

  apply(settings_, display_);
}

void spectrogram_panel::apply(instruments::spectrogram_settings settings,
                              app::spectrogram_display display) {
  settings.width = view_->settings().width;
  display.time_bins = view_->display().time_bins;
  dsp::frequency_view frequency;
  frequency.width = settings.width;
  frequency.low_frequency = settings.low_frequency;
  frequency.high_frequency = settings.high_frequency;
  frequency.axis = settings.axis;
  frequency = dsp::sanitize(frequency, sample_rate_);
  settings.low_frequency = frequency.low_frequency;
  settings.high_frequency = frequency.high_frequency;
  settings.axis = frequency.axis;
  settings_ = settings;
  display_ = app::sanitize(display);
  view_->apply(settings_, display_);
  controls_->set_settings(settings_, display_);
}

}  // namespace gui
