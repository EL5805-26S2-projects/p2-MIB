/* Panel de controles del osciloscopio: canales visibles, escalas,
 * desplazamientos, marcha y detención, disparo y autoescala.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Operar desde la GUI todas las funciones de FR-4 a FR-9 con
 * las escalas exactas de la secuencia 1-2-5 (M1-08).
 */

/**
 * @file scope_controls.cpp
 * @brief Implementation of the oscilloscope controls.
 */

#include "ui/scope_controls.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "instruments/scope_scales.h"
#include "ui/scale_selector.h"
#include "ui/unit_format.h"

namespace gui {

namespace {

/// Vertical position range, in divisions (a trace can be moved off the
/// 8-division screen by up to its height).
constexpr double MAX_VERTICAL_POSITION = 8.0;
/// Horizontal position range, in seconds: the 10 s of history (FR-6),
/// plus the same forward so a screen can be put before the trigger.
constexpr double MAX_HORIZONTAL_POSITION = 10.0;

/// Text of a vertical scale item.
QString fs_per_division_text(double v) {
  return format_full_scale(v) + QStringLiteral("/div");
}

/// Text of a horizontal scale item.
QString seconds_per_division_text(double v) {
  return format_seconds(v) + QStringLiteral("/div");
}

/// The four trigger modes, in the order of the combo box.
constexpr instruments::scope_trigger_mode MODES[] = {
    instruments::scope_trigger_mode::off,
    instruments::scope_trigger_mode::automatic,
    instruments::scope_trigger_mode::normal,
    instruments::scope_trigger_mode::single};

/// Position of @p mode in MODES.
int mode_index(instruments::scope_trigger_mode mode) {
  for (int i = 0; i < 4; ++i) {
    if (MODES[i] == mode) {
      return i;
    }
  }
  return 1;
}

}  // namespace

/**
 * @brief Builds the three groups and the autoscale button, side by side.
 *
 * @details
 * Every widget's change signal is connected to notify(), so any edit
 * produces one settings_changed() with the complete settings.  The
 * buttons emit their own requests.  The widgets start from the default
 * settings of the interface.
 *
 * @param parent  Qt parent.
 */
scope_controls::scope_controls(QWidget* parent) : QWidget(parent) {
  auto* layout = new QHBoxLayout(this);
  layout->setContentsMargins(4, 4, 4, 4);
  layout->addWidget(make_channel_group(0));
  layout->addWidget(make_channel_group(1));
  layout->addWidget(make_horizontal_group());
  layout->addWidget(make_trigger_group());

  autoscale_ = new QPushButton(tr("Autoescala"), this);
  layout->addWidget(autoscale_);
  connect(autoscale_, &QPushButton::clicked, this,
          &scope_controls::autoscale_requested);

  set_settings(instruments::scope_settings{});
}

/**
 * @brief Visible check box, FS/div list and position of one channel.
 *
 * @param c  Channel index (0 = A, 1 = B).
 * @return The group box, owned by this widget.
 */
QGroupBox* scope_controls::make_channel_group(std::size_t c) {
  auto* group = new QGroupBox(
      c == 0 ? tr("Canal A (entrada)") : tr("Canal B (salida)"), this);
  auto* form = new QFormLayout(group);

  visible_[c] = new QCheckBox(tr("Visible"), group);
  form->addRow(visible_[c]);

  vertical_scale_[c] = new scale_selector(instruments::vertical_scales(),
                                          fs_per_division_text, group);
  form->addRow(tr("Escala"), vertical_scale_[c]);

  vertical_position_[c] = new QDoubleSpinBox(group);
  vertical_position_[c]->setRange(-MAX_VERTICAL_POSITION,
                                  MAX_VERTICAL_POSITION);
  vertical_position_[c]->setDecimals(2);
  vertical_position_[c]->setSingleStep(0.1);
  vertical_position_[c]->setSuffix(tr(" div"));
  form->addRow(tr("Posición"), vertical_position_[c]);

  connect(visible_[c], &QCheckBox::toggled, this, [this] { notify(); });
  connect(vertical_scale_[c], &QComboBox::currentIndexChanged, this,
          [this] { notify(); });
  connect(vertical_position_[c], &QDoubleSpinBox::valueChanged, this,
          [this] { notify(); });
  return group;
}

/**
 * @brief s/div list, horizontal position and run/stop button.
 *
 * @details
 * The horizontal position is in seconds; its step follows the scale
 * (one tenth of a division, see refresh_dependent_widgets()), so the
 * arrows move the screen by a visible amount at any scale.  Run/stop is a
 * checkable button: checked means stopped (FR-7).
 *
 * @return The group box.
 */
QGroupBox* scope_controls::make_horizontal_group() {
  auto* group = new QGroupBox(tr("Horizontal"), this);
  auto* form = new QFormLayout(group);

  time_scale_ = new scale_selector(instruments::time_scales(),
                                   seconds_per_division_text, group);
  form->addRow(tr("Escala"), time_scale_);

  horizontal_position_ = new QDoubleSpinBox(group);
  horizontal_position_->setRange(-MAX_HORIZONTAL_POSITION,
                                 MAX_HORIZONTAL_POSITION);
  horizontal_position_->setDecimals(6);
  horizontal_position_->setSuffix(tr(" s"));
  form->addRow(tr("Posición"), horizontal_position_);

  run_stop_ = new QPushButton(tr("Detener"), group);
  run_stop_->setCheckable(true);
  form->addRow(run_stop_);

  connect(time_scale_, &QComboBox::currentIndexChanged, this,
          [this] { notify(); });
  connect(horizontal_position_, &QDoubleSpinBox::valueChanged, this,
          [this] { notify(); });
  connect(run_stop_, &QPushButton::toggled, this, [this] { notify(); });
  return group;
}

/**
 * @brief Mode, source, slope, level, position and rearm of the trigger.
 *
 * @details
 * The level is in FS with a step of one tenth of a division of the source
 * channel; the position is the percentage of the screen width where the
 * trigger instant sits (trigger_position * 100).  "Rearmar" is only
 * enabled in single mode.
 *
 * @return The group box.
 */
QGroupBox* scope_controls::make_trigger_group() {
  auto* group = new QGroupBox(tr("Disparo"), this);
  auto* form = new QFormLayout(group);

  trigger_mode_ = new QComboBox(group);
  trigger_mode_->addItems(
      {tr("Inactivo"), tr("Automático"), tr("Normal"), tr("Único")});
  form->addRow(tr("Modo"), trigger_mode_);

  trigger_source_ = new QComboBox(group);
  trigger_source_->addItems({tr("A"), tr("B")});
  form->addRow(tr("Fuente"), trigger_source_);

  trigger_slope_ = new QComboBox(group);
  trigger_slope_->addItems({tr("Subida"), tr("Bajada")});
  form->addRow(tr("Pendiente"), trigger_slope_);

  trigger_level_ = new QDoubleSpinBox(group);
  trigger_level_->setRange(-1.0, 1.0);
  trigger_level_->setDecimals(4);
  trigger_level_->setSuffix(tr(" FS"));
  form->addRow(tr("Nivel"), trigger_level_);

  trigger_position_ = new QDoubleSpinBox(group);
  trigger_position_->setRange(0.0, 100.0);
  trigger_position_->setDecimals(0);
  trigger_position_->setSingleStep(5.0);
  trigger_position_->setSuffix(tr(" %"));
  form->addRow(tr("Posición"), trigger_position_);

  rearm_ = new QPushButton(tr("Rearmar"), group);
  form->addRow(rearm_);

  for (QComboBox* box : {trigger_mode_, trigger_source_, trigger_slope_}) {
    connect(box, &QComboBox::currentIndexChanged, this, [this] { notify(); });
  }
  for (QDoubleSpinBox* spin : {trigger_level_, trigger_position_}) {
    connect(spin, &QDoubleSpinBox::valueChanged, this, [this] { notify(); });
  }
  connect(rearm_, &QPushButton::clicked, this,
          &scope_controls::rearm_requested);
  return group;
}

/**
 * @brief Writes @p settings into the widgets.
 *
 * @details
 * QSignalBlocker silences each widget while it is updated, so showing
 * settings that came from elsewhere (autoscale, start-up) does not emit
 * settings_changed() back.
 *
 * @param settings  Settings to show.
 */
void scope_controls::set_settings(const instruments::scope_settings& settings) {
  shown_ = settings;
  for (std::size_t c = 0; c < instruments::CHANNEL_COUNT; ++c) {
    const QSignalBlocker b1(visible_[c]);
    const QSignalBlocker b2(vertical_scale_[c]);
    const QSignalBlocker b3(vertical_position_[c]);
    visible_[c]->setChecked(settings.visible[c]);
    vertical_scale_[c]->set_value(settings.fs_per_division[c]);
    vertical_position_[c]->setValue(settings.vertical_position[c]);
  }
  {
    const QSignalBlocker b1(time_scale_);
    const QSignalBlocker b2(horizontal_position_);
    const QSignalBlocker b3(run_stop_);
    time_scale_->set_value(settings.seconds_per_division);
    horizontal_position_->setValue(settings.horizontal_position);
    run_stop_->setChecked(!settings.running);
  }
  {
    const QSignalBlocker b1(trigger_mode_);
    const QSignalBlocker b2(trigger_source_);
    const QSignalBlocker b3(trigger_slope_);
    const QSignalBlocker b4(trigger_level_);
    const QSignalBlocker b5(trigger_position_);
    trigger_mode_->setCurrentIndex(mode_index(settings.trigger_mode));
    trigger_source_->setCurrentIndex(
        static_cast<int>(instruments::index(settings.trigger.source)));
    trigger_slope_->setCurrentIndex(
        settings.trigger.edge == instruments::slope::rising ? 0 : 1);
    trigger_level_->setValue(settings.trigger.level);
    trigger_position_->setValue(settings.trigger_position * 100.0);
  }
  refresh_dependent_widgets();
}

/**
 * @brief Settings as the widgets show them.
 *
 * @details
 * Starts from the last settings shown, so fields without a widget (the
 * width P, which the display decides) keep their value.
 *
 * @return The settings.
 */
instruments::scope_settings scope_controls::current_settings() const {
  instruments::scope_settings s = shown_;
  for (std::size_t c = 0; c < instruments::CHANNEL_COUNT; ++c) {
    s.visible[c] = visible_[c]->isChecked();
    s.fs_per_division[c] = vertical_scale_[c]->value();
    s.vertical_position[c] = vertical_position_[c]->value();
  }
  s.seconds_per_division = time_scale_->value();
  s.horizontal_position = horizontal_position_->value();
  s.running = !run_stop_->isChecked();
  s.trigger_mode = MODES[trigger_mode_->currentIndex()];
  s.trigger.source = trigger_source_->currentIndex() == 0
                         ? instruments::channel::a
                         : instruments::channel::b;
  s.trigger.edge = trigger_slope_->currentIndex() == 0
                       ? instruments::slope::rising
                       : instruments::slope::falling;
  s.trigger.level = static_cast<float>(trigger_level_->value());
  s.trigger_position = trigger_position_->value() / 100.0;
  return s;
}

/**
 * @brief Reads the widgets, updates what depends on them and emits.
 */
void scope_controls::notify() {
  shown_ = current_settings();
  refresh_dependent_widgets();
  emit settings_changed(shown_);
}

/**
 * @brief Steps and labels that follow the current settings.
 *
 * @details
 * - Horizontal position step: one tenth of a division (s/div / 10).
 * - Level step: one tenth of a division of the source channel.
 * - Run/stop text: "Detener" while running, "Continuar" while stopped.
 * - "Rearmar" only in single mode, the only one it affects.
 */
void scope_controls::refresh_dependent_widgets() {
  horizontal_position_->setSingleStep(shown_.seconds_per_division / 10.0);
  trigger_level_->setSingleStep(
      shown_.fs_per_division[instruments::index(shown_.trigger.source)] / 10.0);
  run_stop_->setText(shown_.running ? tr("Detener") : tr("Continuar"));
  rearm_->setEnabled(shown_.trigger_mode ==
                     instruments::scope_trigger_mode::single);
}

}  // namespace gui
