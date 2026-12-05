/**
 * @file mainwindow.h
 * @brief Qt6 main window controller — UI bindings for all DSP stage controls.
 * @version v0.11.0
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
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>
#include <QTimer>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "core/audio_source.h"
#include "dsp/volume.h"

class QLabel;

namespace app {
class scope_link;
}
// app::spectrum_link is an alias of a template: it cannot be declared
// ahead, so its (light) header is included.
#include "app/spectrogram_link.h"
#include "app/spectrum_link.h"

namespace Ui {
class MainWindow;
}

/**
 * @class MainWindow
 * @brief Top-level Qt6 window binding GUI controls to DSP stage parameters.
 *
 * @details
 * Single Responsibility: present UI controls, translate widget events into
 * DSP parameter updates, and coordinate timer-driven display refreshes
 * (current file and backend liveness).
 *
 * All DSP objects are injected by dependency injection (passed by the
 * caller in main.cpp) rather than constructed here.  This keeps the GUI
 * layer decoupled from the audio engine — the window does not know how
 * audio is routed, which backend is active, or how filters are computed.
 *
 * @par Bypass controls
 * Each DSP stage (the volume) has a checkbox in the
 * UI that calls @c set_enabled() on the corresponding stage.  When a stage
 * is disabled it outputs an unmodified copy of its input (passthrough),
 * allowing A/B comparisons without interrupting audio streaming.
 */
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  /// @brief What the status bar reports about the capture of A and B.
  struct capture_status {
    std::size_t processed_frames = 0;  ///< Frames given to the instruments.
    std::size_t dropped_frames = 0;    ///< Frames the queue had to drop.
  };

  /**
   * @brief Constructs the main window with all DSP dependencies injected.
   *
   * @param backend_name String identifying the active audio server.
   * @param sample_rate  Negotiated hardware sampling rate in Hz.
   * @param block_size   Negotiated hardware period size in frames.
   * @param source  Audio routing multiplexer (microphone / file).
   * @param volume  Gain stage.
   * @param is_alive  Polled at ~10 Hz (see gui_timer_). Returns false once
   *                  the backend has hit a condition it cannot recover
   *                  from (see audio_backend::is_alive()) — MainWindow
   *                  reports it and quits the application. Deliberately
   *                  a predicate, not an audio_engine reference: this
   *                  class does not otherwise know the engine exists
   *                  (see the class-level design note above), and a
   *                  bare bool would need someone to poll the backend
   *                  from the real-time thread, which is not allowed.
   *                  May be empty (default) — e.g. for tests that
   *                  construct a MainWindow without a running engine.
   * @param read_capture_status  Polled at ~10 Hz for the status bar; may
   *                  be empty.
   * @param scope_link  Link with the oscilloscope's thread; when empty the
   *                  oscilloscope tab shows a placeholder (tests).
   * @param spectrum_link  Link with the analyzer's thread; when empty the
   *                  analyzer tab shows a placeholder.
   * @param spectrogram_link  Link with the spectrogram's thread; when empty
   *                  the spectrogram tab shows a placeholder.
   * @param parent    Optional Qt parent widget.
   */
  explicit MainWindow(
      std::string_view backend_name, std::size_t sample_rate,
      std::size_t block_size,
      std::shared_ptr<dsp::routed_audio_source<float>> source,
      std::shared_ptr<dsp::volume<float>> volume,
      std::function<bool()> is_alive = {},
      std::function<capture_status()> read_capture_status = {},
      std::shared_ptr<app::scope_link> scope_link = {},
      std::shared_ptr<app::spectrum_link> spectrum_link = {},
      std::shared_ptr<app::spectrogram_link> spectrogram_link = {},
      QWidget* parent = nullptr);

  ~MainWindow() override;

  /**
   * @brief Displays the path of the currently loaded audio file.
   * @param path  Filesystem path to show in the file-path line edit.
   */
  void set_file_path(const std::string& path);

 private slots:
  // Audio source controls
  void on_openFileButton_clicked();
  void on_fileRadio_toggled(bool checked);
  void on_micRadio_toggled(bool checked);

  // Volume control
  void on_volumeCheckBox_toggled(bool checked);
  void on_volumeSlider_valueChanged(int value);

  /**
   * @brief Mirrors the file currently being decoded into filePathEdit.
   *
   * Driven by @c gui_timer_.  Writes only when the playing file actually
   * changes, so it does not fight the cursor on every tick.  When the
   * playlist drains, the reader keeps reporting the last file, so its name
   * stays in the box and Enter replays it.
   */
  void update_current_file_display();

  /**
   * @brief Notices a dead backend and quits the application.
   *
   * Driven by @c gui_timer_, same as the other periodic slots. Polling
   * is deliberate: the backend's real-time thread is the only place
   * that detects the underlying condition (see
   * audio_backend::is_alive()), and it must not call into Qt directly.
   * No-op once is_alive_ is empty or has already reported false once.
   */
  void check_backend_alive();

  /// @brief Shows the processed and dropped frames of the capture.
  void update_capture_status();

 protected:
  /**
   * @brief Intercepts Return/Enter in filePathEdit to read key modifiers.
   *
   * @c QLineEdit::returnPressed carries no modifier information, so the
   * three enqueue modes cannot be distinguished through that signal.  This
   * filter inspects @c QKeyEvent::modifiers() instead:
   *
   *   - Enter        → append to the end of the queue
   *   - Shift+Enter  → play right after the current file
   *   - Ctrl+Enter   → abort the current file and play this one now
   *
   * @return true when the key was consumed, false to pass it on.
   */
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  /// Shared handler for the three enqueue modes; @p mode selects which.
  enum class enqueue_mode { append, next, now };
  void enqueue_current_path(enqueue_mode mode);

  /// Adds one tab per instrument below the source and volume controls.
  void add_instrument_views(
      std::shared_ptr<app::scope_link> scope_link,
      std::shared_ptr<app::spectrum_link> spectrum_link,
      std::shared_ptr<app::spectrogram_link> spectrogram_link,
      double sample_rate);

  std::unique_ptr<Ui::MainWindow> ui;

  std::shared_ptr<dsp::routed_audio_source<float>> source_;
  std::shared_ptr<dsp::volume<float>> volume_;

  /// Timer driving current-file and backend-liveness updates at ~10 Hz.
  QTimer gui_timer_;

  /// Last path written into filePathEdit by update_current_file_display(),
  /// used to detect when the playing file actually changes.
  QString displayed_file_;

  /// See the is_alive constructor parameter. May be empty.
  std::function<bool()> is_alive_;

  /// Set once check_backend_alive() has reported a dead backend, so it
  /// only reports (and quits) once even though gui_timer_ keeps ticking
  /// during the shutdown QApplication::quit() starts.
  bool backend_death_reported_{false};

  /// See the read_capture_status constructor parameter. May be empty.
  std::function<capture_status()> read_capture_status_;

  /// Status-bar label of the capture; owned by the status bar.
  QLabel* capture_label_{nullptr};
};

#endif  // MAINWINDOW_H
