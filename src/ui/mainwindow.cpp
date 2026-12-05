/**
 * @file mainwindow.cpp
 * @brief Qt6 MainWindow slot implementations.
 * @version v0.12.0
 *
 * Copyright (C) 2023-2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 *
 * 3. Neither the name of the authors nor the names of its contributors
 *    may be used to endorse or promote products derived from this
 *    software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

/* Modificación: vistas de los tres instrumentos y estado de la captura.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Esqueleto de la ventana principal del Proyecto 2 (M0-08):
 * pestañas de osciloscopio, analizador y espectrograma con los colores de
 * A y B, y muestras entregadas y perdidas en la barra de estado.
 *
 * Modificación: pestaña del osciloscopio con su pantalla real.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: La ventana recibe el enlace del osciloscopio y pone su
 * panel en lugar de la vista provisional (M1-07).
 *
 * Modificación: pestaña del analizador con su pantalla y sus controles.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: La ventana recibe el enlace del analizador y pone su panel
 * en lugar de la vista provisional (#27, #28).
 *
 * Modificación: pestaña del espectrograma con su pantalla real.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-3): la ventana recibe el enlace del
 * espectrograma y pone su pantalla en lugar de la vista provisional.
 *
 * Modificación: pestaña del espectrograma con controles debajo de la vista.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #42 (FR-16 a FR-20): conectar el panel de controles con el
 * enlace existente del espectrograma.
 */

#include "ui/mainwindow.h"

#include <QApplication>
#include <QFileDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QStatusBar>
#include <QString>
#include <QTabWidget>
#include <iostream>
#include <utility>

#include "instruments/oscilloscope.h"
#include "ui/instrument_placeholder.h"
#include "ui/scope_panel.h"
#include "ui/spectrogram_panel.h"
#include "ui/spectrum_panel.h"
#include "ui_mainwindow.h"

// Volume slider range: [-30, +12] dB mapped from integer [-30, 12].
// The slider step is 1 dB.
static constexpr float VOLUME_SLIDER_SCALE = 1.0f;

// Graticule of the analyzer and the spectrogram placeholders: 10 x 10.
static constexpr int SPECTRUM_DIVISIONS = 10;

// Initial size of the window, room for the instrument displays.
static constexpr int WINDOW_WIDTH = 1100;
static constexpr int WINDOW_HEIGHT = 800;

MainWindow::MainWindow(std::string_view backend_name, std::size_t sample_rate,
                       std::size_t block_size,
                       std::shared_ptr<dsp::routed_audio_source<float>> source,
                       std::shared_ptr<dsp::volume<float>> volume,
                       std::function<bool()> is_alive,
                       std::function<capture_status()> read_capture_status,
                       std::shared_ptr<app::scope_link> scope_link,
                       std::shared_ptr<app::spectrum_link> spectrum_link,
                       std::shared_ptr<app::spectrogram_link> spectrogram_link,
                       QWidget* parent)
    : QMainWindow(parent),
      ui(std::make_unique<Ui::MainWindow>()),
      source_(std::move(source)),
      volume_(std::move(volume)),
      is_alive_(std::move(is_alive)),
      read_capture_status_(std::move(read_capture_status)) {
  ui->setupUi(this);
  resize(WINDOW_WIDTH, WINDOW_HEIGHT);
  add_instrument_views(std::move(scope_link), std::move(spectrum_link),
                       std::move(spectrogram_link),
                       static_cast<double>(sample_rate));

  // Push the initial widget states into the DSP objects.
  //
  // Qt does NOT emit toggled()/valueChanged() during setupUi(), so without
  // this block a checkbox and its corresponding enabled_ flag can disagree
  // silently until the user happens to click.  Doing the sync here makes
  // the .ui file the single source of truth for startup state; the member
  // initialisers in the DSP headers are only a fallback for code that
  // constructs a stage without a GUI (the unit tests, for example).
  //
  // The volume ships enabled.
  if (volume_)
    volume_->set_enabled(ui->volumeCheckBox->isChecked());

  on_volumeSlider_valueChanged(ui->volumeSlider->value());

  // Watch filePathEdit for Return/Enter so the key modifiers can be read;
  // see eventFilter().
  ui->filePathEdit->installEventFilter(this);

  // Display static stream geometry and backend info in the status bar.
  // addPermanentWidget places the label on the far right, safe from
  // being overwritten by transient showMessage() calls.
  auto* status_label = new QLabel(this);
  status_label->setText(
      QString("%1 | %2 Hz | %3 frames")
          .arg(QString::fromUtf8(backend_name.data(), backend_name.size()))
          .arg(sample_rate)
          .arg(block_size));
  statusBar()->addPermanentWidget(status_label);
  capture_label_ = new QLabel(this);
  statusBar()->addWidget(capture_label_);

  // Single timer at ~10 Hz drives every periodic display refresh — fast
  // enough for visual feedback, slow enough not to load the GUI thread.
  connect(&gui_timer_, &QTimer::timeout, this,
          &MainWindow::update_current_file_display);
  connect(&gui_timer_, &QTimer::timeout, this,
          &MainWindow::check_backend_alive);
  connect(&gui_timer_, &QTimer::timeout, this,
          &MainWindow::update_capture_status);
  gui_timer_.start(100);
}

MainWindow::~MainWindow() = default;

// ---------------------------------------------------------------------------
// Public interface
// ---------------------------------------------------------------------------

void MainWindow::set_file_path(const std::string& path) {
  if (!path.empty()) {
    const QString qpath = QString::fromStdString(path);
    ui->filePathEdit->setText(qpath);
    // Keep displayed_file_ in step with what is actually on screen.
    // Without this the periodic refresh would see a mismatch and rewrite
    // the field on its next tick, which is harmless but pointless.
    displayed_file_ = qpath;
    ui->fileRadio->setChecked(true);
  }
}

// ---------------------------------------------------------------------------
// Audio source slots
// ---------------------------------------------------------------------------

void MainWindow::on_openFileButton_clicked() {
  const QString filter = tr("Audio Files (*.wav *.flac *.aiff *.ogg)");
  const QString fileName =
      QFileDialog::getOpenFileName(this, tr("Open Audio File"), QString(),
                                   filter, nullptr, QFileDialog::ReadOnly);

  if (!fileName.isEmpty()) {
    set_file_path(fileName.toStdString());
    if (source_) {
      source_->load_file(fileName.toStdString());
    }
  }
}

void MainWindow::on_fileRadio_toggled(bool checked) {
  if (checked && source_) {
    source_->set_use_file(true);
  }
}

void MainWindow::on_micRadio_toggled(bool checked) {
  if (checked && source_) {
    source_->set_use_file(false);
  }
}

// ---------------------------------------------------------------------------
// Volume slots
// ---------------------------------------------------------------------------

void MainWindow::on_volumeCheckBox_toggled(bool checked) {
  if (volume_) {
    volume_->set_enabled(checked);
  }
}

void MainWindow::on_volumeSlider_valueChanged(int value) {
  // Slider integer value maps 1:1 to dB.
  const float db = static_cast<float>(value) * VOLUME_SLIDER_SCALE;

  if (volume_) {
    volume_->set_gain_db(db);
  }

  // Echo the value back to the GUI.  Note this reports the SLIDER value,
  // not the gain the DSP object actually applied: set_gain_db() clamps
  // internally, so at the extremes the two can differ.  Which of the two
  // a UI should display is a real design question — showing the request
  // keeps the label consistent with the control the user is holding.
  ui->volumeValueLabel->setText(QString::number(db, 'f', 1) + " dB");
}

// ---------------------------------------------------------------------------
// File path field: Enter / Shift+Enter / Ctrl+Enter
// ---------------------------------------------------------------------------

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
  if (watched == ui->filePathEdit && event->type() == QEvent::KeyPress) {
    auto* key = static_cast<QKeyEvent*>(event);
    if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
      const auto mods = key->modifiers();
      if (mods & Qt::ControlModifier) {
        enqueue_current_path(enqueue_mode::now);
      } else if (mods & Qt::ShiftModifier) {
        enqueue_current_path(enqueue_mode::next);
      } else {
        enqueue_current_path(enqueue_mode::append);
      }
      return true;  // consume the key
    }
  }
  return QMainWindow::eventFilter(watched, event);
}

void MainWindow::enqueue_current_path(enqueue_mode mode) {
  const QString path = ui->filePathEdit->text();
  if (path.isEmpty() || !source_) {
    return;
  }
  const std::string p = path.toStdString();

  // No existence check here on purpose.  The reader skips files it cannot
  // open, and a wrong path must stay visible so the user can correct it —
  // she may be about to create the file, or is still editing the name.
  switch (mode) {
    case enqueue_mode::append:
      source_->load_file(p);
      break;
    case enqueue_mode::next:
      source_->play_file_next(p);
      break;
    case enqueue_mode::now:
      source_->play_file_now(p);
      break;
  }

  // Route to file input, so the enqueued file is actually audible even if
  // the user was previously listening to the microphone.
  ui->fileRadio->setChecked(true);
}

// ---------------------------------------------------------------------------
// Periodic display update
// ---------------------------------------------------------------------------

void MainWindow::update_current_file_display() {
  if (!source_) {
    return;
  }
  const QString playing = QString::fromStdString(source_->current_file());

  // Nothing has ever played, or the same file is still playing: leave the
  // field alone.  The change check is what keeps this from stamping on the
  // user's cursor ten times a second.
  if (playing.isEmpty() || playing == displayed_file_) {
    return;
  }

  displayed_file_ = playing;
  ui->filePathEdit->setText(playing);
}

void MainWindow::check_backend_alive() {
  if (backend_death_reported_ || !is_alive_ || is_alive_()) {
    return;
  }
  backend_death_reported_ = true;

  // The backend already logged the specific reason (see
  // audio_backend::mark_fatal_error()) to stderr; this is the
  // GUI-visible half of the same report.
  statusBar()->showMessage(
      "Audio backend stopped unexpectedly — see the console for why. "
      "Closing.");
  std::cerr << "E> MainWindow: backend reported is_alive() == false; "
               "quitting.\n";
  QApplication::quit();
}

void MainWindow::update_capture_status() {
  if (!read_capture_status_ || capture_label_ == nullptr) {
    return;
  }
  const capture_status status = read_capture_status_();
  capture_label_->setText(tr("A/B: %1 muestras | perdidas: %2")
                              .arg(status.processed_frames)
                              .arg(status.dropped_frames));
}

// ---------------------------------------------------------------------------
// Instrument displays
// ---------------------------------------------------------------------------

/**
 * @brief Tabs of the three instruments.
 *
 * The oscilloscope tab is its real panel when there is a link with the
 * instrument thread, and the placeholder otherwise (a MainWindow built
 * without an engine, as in tests).
 *
 * @param scope_link  Link with the oscilloscope's thread; may be empty.
 * @param spectrum_link  Link with the analyzer's thread; may be empty.
 * @param spectrogram_link  Link with the spectrogram's thread; may be empty.
 * @param sample_rate  Sampling rate F_s of the signals on screen.
 */
void MainWindow::add_instrument_views(
    std::shared_ptr<app::scope_link> scope_link,
    std::shared_ptr<app::spectrum_link> spectrum_link,
    std::shared_ptr<app::spectrogram_link> spectrogram_link,
    double sample_rate) {
  auto* tabs = new QTabWidget(this);
  if (scope_link) {
    tabs->addTab(new gui::scope_panel(std::move(scope_link)),
                 tr("Osciloscopio"));
  } else {
    tabs->addTab(new gui::instrument_placeholder(
                     tr("Osciloscopio"),
                     static_cast<int>(instruments::HORIZONTAL_DIVISIONS),
                     static_cast<int>(instruments::VERTICAL_DIVISIONS)),
                 tr("Osciloscopio"));
  }
  if (spectrum_link) {
    tabs->addTab(new gui::spectrum_panel(std::move(spectrum_link), sample_rate),
                 tr("Analizador de espectro"));
  } else {
    tabs->addTab(
        new gui::instrument_placeholder(tr("Analizador de espectro"),
                                        SPECTRUM_DIVISIONS, SPECTRUM_DIVISIONS),
        tr("Analizador de espectro"));
  }
  if (spectrogram_link) {
    tabs->addTab(
        new gui::spectrogram_panel(std::move(spectrogram_link), sample_rate),
        tr("Espectrograma"));
  } else {
    tabs->addTab(
        new gui::instrument_placeholder(tr("Espectrograma"), SPECTRUM_DIVISIONS,
                                        SPECTRUM_DIVISIONS),
        tr("Espectrograma"));
  }
  // Stretch 1: the displays take every pixel the controls leave free.
  ui->mainLayout->addWidget(tabs, 1);
}
