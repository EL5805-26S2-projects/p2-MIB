/* Controles del disparo del analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04), ver include/ui/spectrum_trigger_controls.h.
 */

/**
 * @file spectrum_trigger_controls.cpp
 * @brief Implementation of the analyzer's trigger controls.
 */

#include "ui/spectrum_trigger_controls.h"

#include <QComboBox>
#include <QFormLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <iterator>

namespace gui {

namespace {

/// The three trigger modes of the analyzer, in the order of the combo box.
constexpr instruments::spectrum_trigger_mode MODES[] = {
    instruments::spectrum_trigger_mode::off,
    instruments::spectrum_trigger_mode::normal,
    instruments::spectrum_trigger_mode::single};

/// Index of @p mode in the combo box.
int mode_index(instruments::spectrum_trigger_mode mode) {
  for (int i = 0; i < static_cast<int>(std::size(MODES)); ++i) {
    if (MODES[i] == mode) {
      return i;
    }
  }
  return 0;
}

/// Step of the level box, in FS: the analyzer has no FS/div to follow.
constexpr double LEVEL_STEP = 0.01;

}  // namespace

spectrum_trigger_controls::spectrum_trigger_controls(QWidget* parent)
    : QGroupBox(tr("Disparo"), parent) {
  auto* form = new QFormLayout(this);

  mode_ = new QComboBox(this);
  mode_->addItems({tr("Inactivo"), tr("Normal"), tr("Único")});
  form->addRow(tr("Modo"), mode_);

  condition_ = std::make_unique<trigger_condition_form>(form, this,
                                                        [this] { notify(); });
  condition_->set_level_step(LEVEL_STEP);

  rearm_ = new QPushButton(tr("Rearmar"), this);
  form->addRow(rearm_);

  connect(mode_, &QComboBox::currentIndexChanged, this, [this] { notify(); });
  connect(rearm_, &QPushButton::clicked, this,
          &spectrum_trigger_controls::rearm_requested);
  refresh_enabled();
}

void spectrum_trigger_controls::set_settings(
    const instruments::spectrum_settings& settings) {
  {
    const QSignalBlocker blocker(mode_);
    mode_->setCurrentIndex(mode_index(settings.trigger_mode));
  }
  condition_->set_condition(settings.trigger);
  refresh_enabled();
}

void spectrum_trigger_controls::notify() {
  refresh_enabled();
  emit trigger_changed(mode(), condition_->condition());
}

instruments::spectrum_trigger_mode spectrum_trigger_controls::mode() const {
  return MODES[mode_->currentIndex()];
}

void spectrum_trigger_controls::refresh_enabled() {
  rearm_->setEnabled(mode() == instruments::spectrum_trigger_mode::single);
}

}  // namespace gui
