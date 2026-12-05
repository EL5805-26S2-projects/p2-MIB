/* Implementación de los controles del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #42 (FR-16 a FR-20), ver
 * include/ui/spectrogram_controls.h.
 */

#include "ui/spectrogram_controls.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "dsp/analysis_window.h"
#include "instruments/instrument_types.h"

namespace gui {

namespace {

QDoubleSpinBox* make_spin(double minimum, double maximum, int decimals,
                          const QString& suffix, QWidget* parent) {
  auto* spin = new QDoubleSpinBox(parent);
  spin->setRange(minimum, maximum);
  spin->setDecimals(decimals);
  spin->setSuffix(suffix);
  spin->setKeyboardTracking(false);
  spin->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
  return spin;
}

}  // namespace

spectrogram_controls::spectrogram_controls(QWidget* parent) : QWidget(parent) {
  auto* channels = new QGroupBox(tr("Canales visibles"), this);
  auto* channel_layout = new QVBoxLayout(channels);
  channel_a_ = new QCheckBox(tr("Canal A"), channels);
  channel_b_ = new QCheckBox(tr("Canal B"), channels);
  channel_a_->setObjectName(QStringLiteral("spectrogramChannelA"));
  channel_b_->setObjectName(QStringLiteral("spectrogramChannelB"));
  channel_layout->addWidget(channel_a_);
  channel_layout->addWidget(channel_b_);

  auto* window_group = new QGroupBox(tr("Ventana y traslape"), this);
  auto* window_form = new QFormLayout(window_group);
  window_ms_ = make_spin(5.0, 500.0, 1, tr(" ms"), window_group);
  window_ms_->setObjectName(QStringLiteral("spectrogramWindowMs"));
  resolution_hz_ = make_spin(dsp::analysis_window::resolution_of(0.5),
                             dsp::analysis_window::resolution_of(0.005), 1,
                             tr(" Hz"), window_group);
  resolution_hz_->setObjectName(QStringLiteral("spectrogramResolutionHz"));
  overlap_percent_ = make_spin(0.0, 90.0, 0, tr(" %"), window_group);
  overlap_percent_->setObjectName(QStringLiteral("spectrogramOverlapPercent"));
  hop_ms_ = new QLabel(window_group);
  hop_ms_->setObjectName(QStringLiteral("spectrogramHopMs"));
  hop_ms_->setMinimumWidth(72);
  window_form->addRow(tr("Tw"), window_ms_);
  window_form->addRow(tr("ΔFw"), resolution_hz_);
  window_form->addRow(tr("Traslape"), overlap_percent_);
  window_form->addRow(tr("Avance H"), hop_ms_);

  auto* display_group = new QGroupBox(tr("Vista"), this);
  auto* display_form = new QFormLayout(display_group);
  visible_seconds_ =
      make_spin(app::MIN_VISIBLE_SECONDS, app::MAX_VISIBLE_SECONDS, 1, tr(" s"),
                display_group);
  visible_seconds_->setObjectName(QStringLiteral("spectrogramVisibleSeconds"));
  axis_ = new QComboBox(display_group);
  axis_->setObjectName(QStringLiteral("spectrogramFrequencyAxis"));
  axis_->addItem(tr("Lineal"));
  axis_->addItem(tr("Logarítmico"));
  display_form->addRow(tr("Tiempo visible"), visible_seconds_);
  display_form->addRow(tr("Frecuencia"), axis_);

  auto* color_group = new QGroupBox(tr("Escala de color"), this);
  auto* color_form = new QFormLayout(color_group);
  upper_dbfs_ = make_spin(-120.0, 0.0, 1, tr(" dBFS"), color_group);
  upper_dbfs_->setObjectName(QStringLiteral("spectrogramUpperDbfs"));
  range_db_ = make_spin(20.0, 120.0, 0, tr(" dB"), color_group);
  range_db_->setObjectName(QStringLiteral("spectrogramRangeDb"));
  color_form->addRow(tr("Nivel superior"), upper_dbfs_);
  color_form->addRow(tr("Rango dinámico"), range_db_);

  running_button_ = new QPushButton(tr("Detener"), this);
  running_button_->setObjectName(QStringLiteral("spectrogramRunning"));
  running_button_->setCheckable(true);
  running_button_->setChecked(true);
  running_button_->setToolTip(tr("Detiene o reanuda la imagen"));

  auto* row = new QHBoxLayout;
  row->setContentsMargins(4, 2, 4, 2);
  row->addWidget(channels);
  row->addWidget(window_group);
  row->addWidget(display_group);
  row->addWidget(color_group);
  row->addWidget(running_button_);
  row->addStretch(1);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addLayout(row);

  connect(channel_a_, &QCheckBox::toggled, this, [this] { notify_settings(); });
  connect(channel_b_, &QCheckBox::toggled, this, [this] { notify_settings(); });
  connect(window_ms_, &QDoubleSpinBox::valueChanged, this, [this](double ms) {
    const QSignalBlocker blocker(resolution_hz_);
    resolution_hz_->setValue(dsp::analysis_window::resolution_of(ms / 1000.0));
    update_hop_label();
    notify_settings();
  });
  connect(
      resolution_hz_, &QDoubleSpinBox::valueChanged, this, [this](double hz) {
        const QSignalBlocker blocker(window_ms_);
        window_ms_->setValue(dsp::analysis_window::duration_for(hz) * 1000.0);
        update_hop_label();
        notify_settings();
      });
  connect(overlap_percent_, &QDoubleSpinBox::valueChanged, this, [this] {
    update_hop_label();
    notify_settings();
  });
  connect(visible_seconds_, &QDoubleSpinBox::valueChanged, this,
          [this] { notify_settings(); });
  connect(axis_, &QComboBox::currentIndexChanged, this,
          [this] { notify_settings(); });
  connect(upper_dbfs_, &QDoubleSpinBox::valueChanged, this,
          [this] { notify_color_scale(); });
  connect(range_db_, &QDoubleSpinBox::valueChanged, this,
          [this] { notify_color_scale(); });
  connect(running_button_, &QPushButton::toggled, this, [this](bool running) {
    running_button_->setText(running ? tr("Detener") : tr("Iniciar"));
    emit running_changed(running);
  });

  set_settings(shown_settings_, shown_display_);
  set_color_scale(0.0, 80.0);
}

void spectrogram_controls::set_settings(
    const instruments::spectrogram_settings& settings,
    const app::spectrogram_display& display) {
  shown_settings_ = settings;
  shown_display_ = app::sanitize(display);
  const QSignalBlocker b1(channel_a_);
  const QSignalBlocker b2(channel_b_);
  const QSignalBlocker b3(window_ms_);
  const QSignalBlocker b4(resolution_hz_);
  const QSignalBlocker b5(overlap_percent_);
  const QSignalBlocker b6(visible_seconds_);
  const QSignalBlocker b7(axis_);
  channel_a_->setChecked(settings.visible[0]);
  channel_b_->setChecked(settings.visible[1]);
  window_ms_->setValue(settings.window_seconds * 1000.0);
  resolution_hz_->setValue(
      dsp::analysis_window::resolution_of(window_ms_->value() / 1000.0));
  overlap_percent_->setValue(settings.overlap * 100.0);
  visible_seconds_->setValue(shown_display_.visible_seconds);
  axis_->setCurrentIndex(
      settings.axis == instruments::frequency_axis::linear ? 0 : 1);
  update_hop_label();
}

void spectrogram_controls::set_color_scale(double upper_dbfs, double range_db) {
  const QSignalBlocker b1(upper_dbfs_);
  const QSignalBlocker b2(range_db_);
  upper_dbfs_->setValue(upper_dbfs);
  range_db_->setValue(range_db);
}

void spectrogram_controls::set_running(bool running) {
  const QSignalBlocker blocker(running_button_);
  running_button_->setChecked(running);
  running_button_->setText(running ? tr("Detener") : tr("Iniciar"));
}

void spectrogram_controls::update_hop_label() {
  const double advance_ms =
      window_ms_->value() * (1.0 - overlap_percent_->value() / 100.0);
  hop_ms_->setText(tr("%1 ms").arg(advance_ms, 0, 'f', 2));
}

void spectrogram_controls::notify_settings() {
  instruments::spectrogram_settings settings = shown_settings_;
  settings.visible = {channel_a_->isChecked(), channel_b_->isChecked()};
  settings.window_seconds = window_ms_->value() / 1000.0;
  settings.overlap = overlap_percent_->value() / 100.0;
  settings.axis = axis_->currentIndex() == 0
                      ? instruments::frequency_axis::linear
                      : instruments::frequency_axis::logarithmic;
  app::spectrogram_display display = shown_display_;
  display.visible_seconds = visible_seconds_->value();
  emit settings_changed(settings, display);
}

void spectrogram_controls::notify_color_scale() {
  emit color_scale_changed(upper_dbfs_->value(), range_db_->value());
}

}  // namespace gui
