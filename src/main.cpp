/**
 * @file main.cpp
 * @brief Application entry point — wires the audio engine and launches the GUI.
 * @version v0.14.0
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

/* Modificación: ruta del canal B, cola de captura de A y B, hilo de los
 * instrumentos y estado de la captura en la ventana.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Proyecto 2 (M0-06, M0-07, M0-08); main solo crea y conecta
 * los objetos (CON-5), la lógica vive en sus propias clases.
 *
 * Modificación: enlace del osciloscopio entre la GUI y el hilo de los
 * instrumentos.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: main crea el enlace y se lo pasa al hilo de los
 * instrumentos y a la ventana, que lo da al panel del osciloscopio
 * (M1-07).
 *
 * Modificación: enlace del analizador entre la GUI y el hilo de los
 * instrumentos.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: Lo mismo para el analizador de espectro (#27).
 *
 * Modificación: #45, construcción de la ruta integrada con adaptadores
 * suavizados y conexión de sus etapas a la pestaña Audio Controls.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: mantener el armado de la ruta fuera de main (CON-5).
 *
 * Modificación: envolver la fuente existente con controles de pausa y posición.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: mantener la pausa en la capa de aplicación, sin tocar core.
 *
 * Modificación: pasar al estado de captura los xruns del backend para su
 *   inspección durante M5-04.
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: mostrar los contadores observables en la ventana (#48).
 *
 * Modificación: aceptar un archivo CSV opcional de contadores y una duración
 *   para corridas automatizadas de adquisición.
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: medir la cola y los xruns sin instrumentar el callback (#48).
 */

#include <QApplication>
#include <QCoreApplication>
#include <QTimer>
#include <boost/program_options.hpp>
#include <clocale>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "acquisition/frame_queue.h"
#include "app/capture_status_log.h"
#include "app/instrument_worker.h"
#include "app/integrated_route.h"
#include "app/pausable_audio_source.h"
#include "app/scope_link.h"
#include "app/spectrogram_link.h"
#include "app/spectrum_link.h"
#include "backends/backend_probe.h"
#include "backends/backend_selection.h"
#include "core/audio_engine.h"
#include "core/audio_pipeline.h"
#include "core/audio_source.h"
#include "instruments/factory.h"
#include "ui/mainwindow.h"

namespace po = boost::program_options;
namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
  // -----------------------------------------------------------------------
  // 1. Parse command-line options
  // -----------------------------------------------------------------------
  po::options_description desc("PDS scope and spectrum analyzer — options");
  // DESIGN LORE: clang-format cannot lay out Boost's chained option list
  // (it leaves each "(" at the end of the previous line), so this block
  // keeps its one-option-per-entry layout by hand.
  // clang-format off
  desc.add_options()
    ("help,h", "Show this help message and exit.")
    ("files,f", po::value<std::vector<fs::path>>()->multitoken(),
      "Audio files (.wav, .flac, …) to preload into the playlist.")
    ("client,c", po::value<std::string>()->default_value("pds_spec"),
      "Client name registered with the audio server.")
    ("capture-log", po::value<fs::path>(),
      "Write capture counters to a CSV file from the GUI thread.")
    ("capture-duration", po::value<int>(),
      "Quit after N seconds; for automated capture runs.");
  // clang-format on
  dsp::add_backend_options(desc);

  po::variables_map vm;
  try {
    po::store(po::parse_command_line(argc, argv, desc), vm);
    po::notify(vm);
  } catch (const std::exception& e) {
    std::cerr << "Command-line error: " << e.what() << "\n" << desc << "\n";
    return EXIT_FAILURE;
  }

  if (vm.count("help")) {
    std::cout << desc << "\n";
    return EXIT_SUCCESS;
  }
  if (vm.count("capture-duration")) {
    const int seconds = vm["capture-duration"].as<int>();
    if (seconds <= 0 || seconds > std::numeric_limits<int>::max() / 1000) {
      std::cerr
          << "E> --capture-duration must be a positive number of seconds.\n";
      return EXIT_FAILURE;
    }
  }

  // -----------------------------------------------------------------------
  // 2. Initialise Qt application framework
  // -----------------------------------------------------------------------
  QApplication app(argc, argv);
  // DESIGN LORE: QApplication installs the user's locale, and with a
  // Spanish one the C number conversions (std::stod, strtod, printf)
  // switch to a decimal comma.  As the Qt documentation recommends,
  // numbers are set back to the "C" convention right here, so no code in
  // the program (yours included) depends on the machine's language.
  std::setlocale(LC_NUMERIC, "C");

  // -----------------------------------------------------------------------
  // 3. Select and construct the audio backend (Strategy pattern)
  //
  // The backend is selected at runtime via CLI flags.  Both backends
  // implement the dsp::audio_backend interface, so the rest of the code
  // is backend-agnostic.
  // -----------------------------------------------------------------------
  const int n_backends = dsp::backend_flags_given(vm);
  if (n_backends == 0) {
    // No backend specified: probe the system and recommend.
    const core::BackendProbe probe = core::probe_backends();
    core::print_backend_recommendation(probe);
    return EXIT_SUCCESS;
  }
  std::unique_ptr<dsp::audio_backend> backend;
  std::string backend_name;
  try {
    backend = dsp::make_backend(vm, backend_name);
  } catch (const std::exception& e) {
    std::cerr << "E> " << e.what() << "\n";
    return EXIT_FAILURE;
  }

  // -----------------------------------------------------------------------
  // 4. Construct the audio source and DSP pipeline
  // -----------------------------------------------------------------------
  auto source = std::make_shared<app::pausable_audio_source>(
      std::make_shared<dsp::routed_audio_source<float>>());
  auto pipeline = std::make_shared<dsp::audio_pipeline<float>>();

  // -----------------------------------------------------------------------
  // 5. Construct the processing path and the capture of channels A and B
  //
  // Pipeline order:  tap A → hum → equalizer → volume → delay → tap B
  //
  // The taps copy channel A (before the path) and channel B (after it) of
  // the same block into a lock-free queue; see app::build_integrated_route.
  // -----------------------------------------------------------------------
  auto capture_queue = std::make_shared<acquisition::frame_queue>();
  const app::integrated_route route =
      app::build_integrated_route(*pipeline, capture_queue);

  // -----------------------------------------------------------------------
  // 6. Construct the audio engine and initialise the backend
  // -----------------------------------------------------------------------
  auto engine = std::make_unique<dsp::audio_engine<float>>(std::move(backend),
                                                           source, pipeline);

  const std::string client_name = vm["client"].as<std::string>();
  // Preparing the stages may reject the stream format.
  bool initialized = false;
  try {
    initialized = engine->initialize(client_name);
  } catch (const std::exception& e) {
    std::cerr << "E> " << e.what() << "\n";
  }
  if (!initialized) {
    std::cerr << "E> Failed to initialise audio engine (client: " << client_name
              << ").\n";
    return EXIT_FAILURE;
  }

  std::shared_ptr<app::capture_status_log> capture_log;
  if (vm.count("capture-log")) {
    try {
      capture_log = std::make_shared<app::capture_status_log>(
          vm["capture-log"].as<fs::path>(), engine->sample_rate(),
          engine->buffer_size());
    } catch (const std::exception& e) {
      std::cerr << "E> " << e.what() << '\n';
      return EXIT_FAILURE;
    }
  }

  // -----------------------------------------------------------------------
  // 7. Preload audio files from the command line
  // -----------------------------------------------------------------------
  std::string initial_file;
  if (vm.count("files")) {
    for (const auto& file : vm["files"].as<std::vector<fs::path>>()) {
      std::cout << "I> Preloading: " << file << "\n";
      source->load_file(file);
      if (initial_file.empty()) {
        initial_file = file.string();
      }
    }
  }

  // -----------------------------------------------------------------------
  // 8. Start the instrument thread, background workers and audio streaming
  //
  // The instruments run in their own thread, never in the audio callback
  // (NFR-1); the queue was sized when the engine prepared the pipeline.
  // -----------------------------------------------------------------------
  // The GUI and the instruments talk through these links, never directly.
  auto scope_link = std::make_shared<app::scope_link>();
  auto spectrum_link = std::make_shared<app::spectrum_link>();
  auto spectrogram_link = std::make_shared<app::spectrogram_link>();
  app::instrument_worker worker(
      capture_queue,
      app::instrument_set{instruments::make_oscilloscope(),
                          instruments::make_spectrum_analyzer(),
                          instruments::make_spectrogram()},
      app::instrument_worker::DEFAULT_CHUNK_FRAMES, scope_link, spectrum_link,
      spectrogram_link);
  worker.start(static_cast<double>(engine->sample_rate()));
  source->start();
  engine->start();

  // -----------------------------------------------------------------------
  // 9. Show the main window
  // -----------------------------------------------------------------------
  // engine outlives w (it is declared, and therefore destroyed, later
  // in this scope), so capturing its raw pointer here is safe. See
  // MainWindow::is_alive's Doxygen for why this is a predicate rather
  // than a reference to the engine itself.
  // worker and capture_queue outlive w (declared earlier in this scope).
  MainWindow w(
      backend_name, engine->sample_rate(), engine->buffer_size(), source, route,
      [eng = engine.get()] { return eng->is_alive(); },
      [&worker, capture_queue, eng = engine.get(), capture_log] {
        const MainWindow::capture_status status{
            worker.processed_frames(), capture_queue->dropped_frames(),
            eng->counts_xruns(), eng->xruns()};
        if (capture_log) {
          capture_log->record(status.processed_frames, status.dropped_frames,
                              status.counts_xruns, status.xruns);
        }
        return status;
      },
      scope_link, spectrum_link, spectrogram_link);
  if (!initial_file.empty()) {
    w.set_file_path(initial_file);
  }
  w.show();

  if (vm.count("capture-duration")) {
    const int duration_ms = vm["capture-duration"].as<int>() * 1000;
    QTimer::singleShot(duration_ms, &app, &QCoreApplication::quit);
  }

  const int ret = app.exec();

  // -----------------------------------------------------------------------
  // 10. Orderly shutdown — stop audio threads before Qt tears down objects
  // -----------------------------------------------------------------------
  engine->stop();
  worker.stop();
  source->stop();

  return ret;
}
