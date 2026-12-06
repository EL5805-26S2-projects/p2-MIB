/* Construcción y conexión de los controles de la ruta de audio.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: presentar los controles existentes y los adaptadores suavizados.
 */

#include "ui/audio_controls_panel.h"

#include <sndfile.h>

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace gui {
namespace {

QSlider* make_slider(Qt::Orientation orientation, int minimum, int maximum,
                     int value, QWidget* parent) {
  auto* slider = new QSlider(orientation, parent);
  slider->setRange(minimum, maximum);
  slider->setValue(value);
  return slider;
}

QGroupBox* make_group(const QString& title, QVBoxLayout* destination) {
  auto* group = new QGroupBox(title);
  group->setObjectName(title.toLower().replace(' ', "") + "Group");
  destination->addWidget(group);
  return group;
}

}  // namespace

audio_controls_panel::audio_controls_panel(
    std::shared_ptr<app::pausable_audio_source> source,
    std::shared_ptr<dsp::smoothed_hum_filter> hum,
    std::shared_ptr<dsp::smoothed_equalizer> equalizer,
    std::shared_ptr<dsp::smoothed_volume> volume,
    std::shared_ptr<dsp::smoothed_delay> delay, QWidget* parent)
    : QWidget(parent),
      source_(std::move(source)),
      hum_(std::move(hum)),
      equalizer_(std::move(equalizer)),
      volume_(std::move(volume)),
      delay_(std::move(delay)) {
  setObjectName("audioControlsPanel");
  setStyleSheet(
      "QWidget { background: #20242b; color: #e4e8ee; }"
      "QGroupBox { border: 1px solid #46505e; border-radius: 5px;"
      " margin-top: 8px; padding: 8px; font-weight: 600; }"
      "QGroupBox::title { subcontrol-origin: margin; left: 10px;"
      " padding: 0 4px; }"
      "QSlider::groove:horizontal { height: 5px; background: #46505e; }"
      "QSlider::handle:horizontal { width: 13px; margin: -5px 0;"
      " background: #37b8c7; border-radius: 6px; }"
      "QSlider::groove:vertical { width: 5px; background: #46505e; }"
      "QSlider::handle:vertical { height: 13px; margin: 0 -5px;"
      " background: #37b8c7; border-radius: 6px; }");

  auto* layout = new QVBoxLayout(this);
  layout->setSpacing(5);

  auto* source_group = make_group(tr("Audio Source"), layout);
  auto* source_layout = new QVBoxLayout(source_group);
  auto* source_row = new QHBoxLayout();
  mic_radio_ = new QRadioButton(tr("Microphone"), source_group);
  mic_radio_->setObjectName("micRadio");
  mic_radio_->setChecked(true);
  file_radio_ = new QRadioButton(tr("Audio File"), source_group);
  file_radio_->setObjectName("fileRadio");
  file_path_ = new QLineEdit(source_group);
  file_path_->setObjectName("filePathEdit");
  file_path_->installEventFilter(this);
  auto* browse = new QPushButton(tr("Browse..."), source_group);
  browse->setObjectName("openFileButton");
  pause_button_ = new QPushButton(tr("Pause"), source_group);
  pause_button_->setObjectName("pauseAudioButton");
  pause_button_->setCheckable(true);
  pause_button_->setEnabled(false);
  auto* stop_button = new QPushButton(tr("Stop"), source_group);
  stop_button->setObjectName("stopAudioButton");
  source_row->addWidget(mic_radio_);
  source_row->addWidget(file_radio_);
  source_row->addWidget(file_path_, 1);
  source_row->addWidget(browse);
  source_row->addWidget(pause_button_);
  source_row->addWidget(stop_button);
  source_layout->addLayout(source_row);

  auto* playback_row = new QHBoxLayout();
  auto* start_time = new QLabel("0:00", source_group);
  start_time->setObjectName("playbackStartTime");
  playback_slider_ = make_slider(Qt::Horizontal, 0, 0, 0, source_group);
  playback_slider_->setObjectName("audioPlaybackProgress");
  playback_slider_->setAttribute(Qt::WA_TransparentForMouseEvents);
  playback_slider_->setFocusPolicy(Qt::NoFocus);
  playback_time_ = new QLabel("0:00 / 0:00 · Remaining 0:00", source_group);
  playback_time_->setObjectName("audioPlaybackTime");
  playback_row->addWidget(start_time);
  playback_row->addWidget(playback_slider_, 1);
  playback_row->addWidget(playback_time_);
  source_layout->addLayout(playback_row);

  connect(mic_radio_, &QRadioButton::toggled, this, [this](bool checked) {
    if (checked)
      set_file_mode(false);
  });
  connect(file_radio_, &QRadioButton::toggled, this, [this](bool checked) {
    if (checked && source_)
      set_file_mode(true);
  });
  connect(pause_button_, &QPushButton::toggled, this,
          [this](bool paused) { toggle_pause(paused); });
  connect(stop_button, &QPushButton::clicked, this, [this] {
    if (source_)
      source_->stop_playback();
    if (pause_button_->isChecked())
      pause_button_->setChecked(false);
    mic_radio_->setChecked(true);
    frame_baseline_ = 0;
    update_playback_position();
  });
  connect(browse, &QPushButton::clicked, this, [this] {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open Audio File"), QString(),
        tr("Audio Files (*.wav *.flac *.aiff *.ogg)"), nullptr,
        QFileDialog::ReadOnly);
    if (!path.isEmpty()) {
      set_file_path(path.toStdString());
      if (source_)
        source_->load_file(path.toStdString());
      file_radio_->setChecked(true);
    }
  });
  connect(file_path_, &QLineEdit::returnPressed, this,
          [this] { enqueue_path(0); });

  auto* hum_group = make_group(tr("Mains Hum Filter"), layout);
  auto* hum_row = new QHBoxLayout(hum_group);
  auto* hum_enable = new QCheckBox(tr("Remove Mains Hum"), hum_group);
  hum_enable->setObjectName("humEnabled");
  auto* frequency_label = new QLabel(tr("Mains Frequency:"), hum_group);
  auto* frequency = new QComboBox(hum_group);
  frequency->setObjectName("mainsFrequency");
  frequency->addItems({tr("50 Hz"), tr("60 Hz")});
  auto* width_label = new QLabel(tr("Notch Width:"), hum_group);
  auto* width = make_slider(Qt::Horizontal, 1, 20, 2, hum_group);
  width->setObjectName("notchWidth");
  auto* width_value = new QLabel("2 Hz", hum_group);
  width_value->setObjectName("notchWidthValue");
  hum_row->addWidget(hum_enable);
  hum_row->addWidget(frequency_label);
  hum_row->addWidget(frequency);
  hum_row->addWidget(width_label);
  hum_row->addWidget(width, 1);
  hum_row->addWidget(width_value);
  connect(hum_enable, &QCheckBox::toggled, this, [this](bool checked) {
    if (hum_)
      hum_->set_enabled(checked);
  });
  connect(frequency, qOverload<int>(&QComboBox::currentIndexChanged), this,
          [this](int index) {
            if (hum_)
              hum_->set_target_frequency(index == 0 ? 50.0F : 60.0F);
          });
  connect(width, &QSlider::valueChanged, this, [this, width_value](int value) {
    if (hum_)
      hum_->set_bandwidth_hz(static_cast<float>(value));
    width_value->setText(QString::number(value) + " Hz");
  });

  auto* eq_group = make_group(tr("Graphic Equalizer"), layout);
  auto* eq_layout = new QHBoxLayout(eq_group);
  auto* eq_enable = new QCheckBox(tr("Enable Equalizer"), eq_group);
  eq_enable->setObjectName("equalizerEnabled");
  eq_layout->addWidget(eq_enable);
  constexpr std::array<const char*, dsp::EQ_NUM_BANDS> labels{
      "31.5Hz", "63Hz", "125Hz", "250Hz", "500Hz",
      "1kHz",   "2kHz", "4kHz",  "8kHz",  "16kHz"};
  for (std::size_t band = 0; band < dsp::EQ_NUM_BANDS; ++band) {
    auto* column = new QVBoxLayout();
    auto* value = new QLabel("0 dB", eq_group);
    value->setObjectName(QString("eqBandValue%1").arg(band));
    auto* slider = make_slider(Qt::Vertical, -20, 20, 0, eq_group);
    slider->setObjectName(QString("eqBand%1").arg(band));
    slider->setTickPosition(QSlider::TicksBothSides);
    slider->setTickInterval(10);
    auto* label = new QLabel(labels[band], eq_group);
    label->setAlignment(Qt::AlignCenter);
    column->addWidget(value, 0, Qt::AlignHCenter);
    column->addWidget(slider, 1, Qt::AlignHCenter);
    column->addWidget(label, 0, Qt::AlignHCenter);
    eq_layout->addLayout(column, 1);
    connect(slider, &QSlider::valueChanged, this, [this, band, value](int db) {
      if (equalizer_) {
        equalizer_->set_band_gain_db(band, static_cast<float>(db));
      }
      value->setText(QString::number(db) + " dB");
    });
  }
  connect(eq_enable, &QCheckBox::toggled, this, [this](bool checked) {
    if (equalizer_)
      equalizer_->set_enabled(checked);
  });

  auto* volume_group = make_group(tr("Volume"), layout);
  auto* volume_row = new QHBoxLayout(volume_group);
  auto* volume_enable = new QCheckBox(tr("Enable Volume"), volume_group);
  volume_enable->setObjectName("volumeCheckBox");
  volume_enable->setChecked(true);
  auto* gain_title = new QLabel(tr("Gain (dB):"), volume_group);
  auto* gain =
      make_slider(Qt::Horizontal, static_cast<int>(dsp::VOLUME_MIN_DB),
                  static_cast<int>(dsp::VOLUME_MAX_DB), 0, volume_group);
  gain->setObjectName("volumeSlider");
  auto* gain_value = new QLabel("0.0 dB", volume_group);
  gain_value->setObjectName("volumeValueLabel");
  volume_row->addWidget(volume_enable);
  volume_row->addWidget(gain_title);
  volume_row->addWidget(gain, 1);
  volume_row->addWidget(gain_value);
  connect(volume_enable, &QCheckBox::toggled, this, [this](bool checked) {
    if (volume_)
      volume_->set_enabled(checked);
  });
  connect(gain, &QSlider::valueChanged, this, [this, gain_value](int value) {
    if (volume_)
      volume_->set_gain_db(static_cast<float>(value));
    gain_value->setText(QString::number(value, 'f', 1) + " dB");
  });

  auto* delay_group = make_group(tr("Time Effects (Rebound / Echo)"), layout);
  auto* delay_grid = new QVBoxLayout(delay_group);
  auto* mode_row = new QHBoxLayout();
  auto* mode_label = new QLabel(tr("Mode:"), delay_group);
  auto* mode = new QComboBox(delay_group);
  mode->setObjectName("delayMode");
  mode->addItems({tr("Rebote (FIR)"), tr("Eco")});
  mode_row->addWidget(mode_label);
  mode_row->addWidget(mode, 1);
  auto* delay_enable = new QCheckBox(tr("Enable Delay"), delay_group);
  delay_enable->setObjectName("delayEnabled");
  auto* delay_title = new QLabel(tr("Delay:"), delay_group);
  auto* delay_slider = make_slider(Qt::Horizontal, 1, 2000, 250, delay_group);
  delay_slider->setObjectName("delayMilliseconds");
  auto* delay_value = new QLabel("250 ms", delay_group);
  delay_value->setObjectName("delayValue");
  auto* alpha_title = new QLabel(tr("Delayed copy gain (Alpha):"), delay_group);
  auto* alpha = make_slider(Qt::Horizontal, 0, 99, 50, delay_group);
  alpha->setObjectName("delayAlpha");
  auto* alpha_value = new QLabel("0.50", delay_group);
  alpha_value->setObjectName("delayAlphaValue");
  auto* delay_row = new QHBoxLayout();
  delay_row->addWidget(delay_title);
  delay_row->addWidget(delay_slider, 1);
  delay_row->addWidget(delay_value);
  auto* alpha_row = new QHBoxLayout();
  alpha_row->addWidget(alpha_title);
  alpha_row->addWidget(alpha, 1);
  alpha_row->addWidget(alpha_value);
  delay_grid->addLayout(mode_row);
  delay_grid->addLayout(delay_row);
  delay_grid->addLayout(alpha_row);
  delay_grid->addWidget(delay_enable);
  connect(mode, qOverload<int>(&QComboBox::currentIndexChanged), this,
          [this](int index) {
            if (delay_)
              delay_->set_mode(index == 0 ? dsp::delay_mode::rebound
                                          : dsp::delay_mode::echo);
          });
  connect(delay_slider, &QSlider::valueChanged, this,
          [this, delay_value](int value) {
            if (delay_)
              delay_->set_delay_ms(static_cast<float>(value));
            delay_value->setText(QString::number(value) + " ms");
          });
  connect(alpha, &QSlider::valueChanged, this, [this, alpha_value](int value) {
    if (delay_)
      delay_->set_alpha(static_cast<float>(value) / 100.0F);
    alpha_value->setText(QString::number(value / 100.0, 'f', 2));
  });
  connect(delay_enable, &QCheckBox::toggled, this, [this](bool checked) {
    if (delay_)
      delay_->set_enabled(checked);
  });

  layout->addStretch(1);
  if (volume_)
    volume_->set_enabled(volume_enable->isChecked());
}

void audio_controls_panel::set_file_path(const std::string& path) {
  if (path.empty())
    return;
  const QString value = QString::fromStdString(path);
  file_path_->setText(value);
  file_radio_->setChecked(true);
  displayed_file_ = value;
  if (source_)
    frame_baseline_ = source_->playback_frames();
  update_file_metadata(path);
}

void audio_controls_panel::update_current_file_display() {
  if (!source_)
    return;
  const QString playing = QString::fromStdString(source_->current_file());
  if (!playing.isEmpty() && playing != displayed_file_) {
    displayed_file_ = playing;
    file_path_->setText(playing);
    frame_baseline_ = source_->playback_frames();
    update_file_metadata(playing.toStdString());
  }
  update_playback_position();
}

bool audio_controls_panel::eventFilter(QObject* watched, QEvent* event) {
  if (watched == file_path_ && event->type() == QEvent::KeyPress) {
    const auto* key = static_cast<QKeyEvent*>(event);
    if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
      const auto modifiers = key->modifiers();
      enqueue_path((modifiers & Qt::ControlModifier) ? 2
                   : (modifiers & Qt::ShiftModifier) ? 1
                                                     : 0);
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void audio_controls_panel::enqueue_path(int mode) {
  if (!source_ || file_path_->text().isEmpty())
    return;
  const auto path = file_path_->text().toStdString();
  if (mode == 2)
    source_->play_file_now(path);
  else if (mode == 1)
    source_->play_file_next(path);
  else
    source_->load_file(path);
  if (mode == 2)
    frame_baseline_ = 0;
  else if (source_)
    frame_baseline_ = source_->playback_frames();
  set_file_mode(true);
  file_radio_->setChecked(true);
  displayed_file_ = file_path_->text();
  update_file_metadata(path);
}

void audio_controls_panel::update_file_metadata(const std::string& path) {
  if (path == metadata_path_)
    return;
  metadata_path_ = path;
  duration_seconds_ = 0;
  SF_INFO info{};
  SNDFILE* file = sf_open(path.c_str(), SFM_READ, &info);
  if (file != nullptr) {
    if (info.samplerate > 0 && info.frames > 0) {
      const double seconds = static_cast<double>(info.frames) /
                             static_cast<double>(info.samplerate);
      duration_seconds_ = static_cast<std::size_t>(std::ceil(seconds));
    }
    sf_close(file);
  }
  const auto maximum = static_cast<int>(std::min<std::size_t>(
      duration_seconds_,
      static_cast<std::size_t>(std::numeric_limits<int>::max())));
  playback_slider_->setRange(0, maximum);
  update_playback_position();
}

void audio_controls_panel::update_playback_position() {
  if (!playback_slider_ || !playback_time_)
    return;
  std::size_t elapsed = 0;
  if (source_ && source_->sample_rate() > 0) {
    const std::size_t frames = source_->playback_frames();
    const std::size_t played =
        frames >= frame_baseline_ ? frames - frame_baseline_ : 0;
    elapsed = played / source_->sample_rate();
  }
  elapsed = std::min(elapsed, duration_seconds_);
  const std::size_t remaining = duration_seconds_ - elapsed;
  playback_slider_->setValue(static_cast<int>(elapsed));
  const auto format_time = [](std::size_t seconds) {
    return QStringLiteral("%1:%2")
        .arg(seconds / 60)
        .arg(seconds % 60, 2, 10, QLatin1Char('0'));
  };
  playback_time_->setText(QStringLiteral("%1 / %2 · Remaining %3")
                              .arg(format_time(elapsed),
                                   format_time(duration_seconds_),
                                   format_time(remaining)));
}

void audio_controls_panel::set_file_mode(bool enabled) {
  if (!source_)
    return;
  source_->set_file_mode(enabled);
  pause_button_->setEnabled(enabled);
  if (!enabled && pause_button_->isChecked())
    pause_button_->setChecked(false);
}

void audio_controls_panel::toggle_pause(bool paused) {
  if (!source_)
    return;
  source_->set_paused(paused);
  pause_button_->setText(paused ? tr("Resume") : tr("Pause"));
}

}  // namespace gui
