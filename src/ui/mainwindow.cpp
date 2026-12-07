/**
 * @file mainwindow.cpp
 * @brief Qt6 main window and instrument tabs.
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
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * 3. Neither the name of the authors nor the names of its contributors may be
 *    used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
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
 * Razón guía: la ventana recibe el enlace del osciloscopio y pone su panel
 * en lugar de la vista provisional (M1-07).
 *
 * Modificación: pestaña del analizador con su pantalla y sus controles.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: integrar el panel del analizador (#27, #28).
 *
 * Modificación: pestaña del espectrograma con su pantalla real y controles.
 * Generado por: Big Pickle (OpenCode) y Codex
 * Guiado por: Mariano Mora
 * Razón guía: integrar la pantalla y controles del espectrograma (#40, #42).
 *
 * Modificación: #45, pestaña única de controles y cuatro pestañas integradas.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: llevar la configuración de la ruta B a Audio Controls.
 *
 * Modificación: conexión de pausa, stop y progreso del archivo.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: delegar transporte de fuente al panel Audio Controls.
 *
 * Modificación: mostrar el contador de xruns del backend cuando esté
 *   disponible, para verificar la adquisición de M5-04.
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: observar fallos de tiempo real junto con las muestras
 *   descartadas de la cola de captura (#48).
 */

#include "ui/mainwindow.h"

#include <QApplication>
#include <QLabel>
#include <QStatusBar>
#include <QTabWidget>
#include <QWidget>
#include <iostream>
#include <utility>

#include "instruments/oscilloscope.h"
#include "ui/audio_controls_panel.h"
#include "ui/instrument_placeholder.h"
#include "ui/scope_panel.h"
#include "ui/spectrogram_panel.h"
#include "ui/spectrum_panel.h"
#include "ui_mainwindow.h"

namespace {
constexpr int WINDOW_WIDTH = 1100;
constexpr int WINDOW_HEIGHT = 800;
constexpr int SPECTRUM_DIVISIONS = 10;
}  // namespace

MainWindow::MainWindow(std::string_view backend_name, std::size_t sample_rate,
                       std::size_t block_size,
                       std::shared_ptr<app::pausable_audio_source> source,
                       const app::integrated_route& route,
                       std::function<bool()> is_alive,
                       std::function<capture_status()> read_capture_status,
                       std::shared_ptr<app::scope_link> scope_link,
                       std::shared_ptr<app::spectrum_link> spectrum_link,
                       std::shared_ptr<app::spectrogram_link> spectrogram_link,
                       QWidget* parent)
    : QMainWindow(parent),
      ui(std::make_unique<Ui::MainWindow>()),
      is_alive_(std::move(is_alive)),
      read_capture_status_(std::move(read_capture_status)) {
  ui->setupUi(this);
  setStyleSheet(
      "QMainWindow { background: #20242b; color: #e4e8ee; }"
      "QTabWidget::pane { border: 1px solid #46505e; }"
      "QTabBar::tab { background: #2a3039; color: #d5dbe3;"
      " padding: 8px 14px; }"
      "QTabBar::tab:selected { background: #3a4654; }");
  resize(WINDOW_WIDTH, WINDOW_HEIGHT);
  add_instrument_views(std::move(scope_link), std::move(spectrum_link),
                       std::move(spectrogram_link),
                       static_cast<double>(sample_rate), std::move(source),
                       route);

  auto* status_label = new QLabel(this);
  status_label->setText(
      QString("%1 | %2 Hz | %3 frames")
          .arg(QString::fromUtf8(backend_name.data(), backend_name.size()))
          .arg(sample_rate)
          .arg(block_size));
  statusBar()->addPermanentWidget(status_label);
  capture_label_ = new QLabel(this);
  statusBar()->addWidget(capture_label_);

  connect(&gui_timer_, &QTimer::timeout, this,
          &MainWindow::update_current_file_display);
  connect(&gui_timer_, &QTimer::timeout, this,
          &MainWindow::check_backend_alive);
  connect(&gui_timer_, &QTimer::timeout, this,
          &MainWindow::update_capture_status);
  gui_timer_.start(100);
}

MainWindow::~MainWindow() = default;

void MainWindow::set_file_path(const std::string& path) {
  if (audio_controls_)
    audio_controls_->set_file_path(path);
}

void MainWindow::update_current_file_display() {
  if (audio_controls_)
    audio_controls_->update_current_file_display();
}

void MainWindow::check_backend_alive() {
  if (backend_death_reported_ || !is_alive_ || is_alive_())
    return;
  backend_death_reported_ = true;
  statusBar()->showMessage(
      "Audio backend stopped unexpectedly — see the console for why. Closing.");
  std::cerr
      << "E> MainWindow: backend reported is_alive() == false; quitting.\n";
  QApplication::quit();
}

void MainWindow::update_capture_status() {
  if (!read_capture_status_ || capture_label_ == nullptr)
    return;
  const capture_status status = read_capture_status_();
  const QString xrun_status = status.counts_xruns
                                  ? tr("xruns: %1").arg(status.xruns)
                                  : tr("xruns: n/d");
  capture_label_->setText(tr("A/B: %1 muestras | perdidas: %2 | %3")
                              .arg(status.processed_frames)
                              .arg(status.dropped_frames)
                              .arg(xrun_status));
}

void MainWindow::add_instrument_views(
    std::shared_ptr<app::scope_link> scope_link,
    std::shared_ptr<app::spectrum_link> spectrum_link,
    std::shared_ptr<app::spectrogram_link> spectrogram_link, double sample_rate,
    std::shared_ptr<app::pausable_audio_source> source,
    const app::integrated_route& route) {
  auto* tabs = new QTabWidget(this);
  audio_controls_ = new gui::audio_controls_panel(std::move(source), route.hum,
                                                  route.equalizer, route.volume,
                                                  route.delay, tabs);
  tabs->addTab(audio_controls_, tr("Controles de audio"));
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
  ui->mainLayout->addWidget(tabs, 1);
}
