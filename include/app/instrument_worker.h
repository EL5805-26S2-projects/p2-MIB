/* Hilo de los instrumentos: vacía la cola de cuadros {A, B}, entrega las
 * muestras a los tres instrumentos y les pide sus cuadros.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos no pueden crear hilos (CON-3) ni correr en
 * el hilo de audio (NFR-1); la aplicación les da este hilo propio.
 */

/**
 * @file instrument_worker.h
 * @brief Thread that feeds channels A and B to the instruments.
 */

#ifndef APP_INSTRUMENT_WORKER_H
#define APP_INSTRUMENT_WORKER_H

#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

#include "acquisition/frame_queue.h"
#include "instruments/oscilloscope.h"
#include "instruments/spectrogram.h"
#include "instruments/spectrum_analyzer.h"

/**
 * @namespace app
 * @brief Pieces that connect the audio engine, the instruments and the GUI.
 */
namespace app {

/// @brief The three instruments one worker feeds.
struct instrument_set {
  std::unique_ptr<instruments::oscilloscope> oscilloscope;
  std::unique_ptr<instruments::spectrum_analyzer> analyzer;
  std::unique_ptr<instruments::spectrogram> spectrogram;
};

/**
 * @class instrument_worker
 * @brief Owns the instrument thread: pops {A, B} frames from the queue,
 *        pushes them to every instrument and renders their frames.
 *
 * @details
 * The instruments are synchronous and not thread safe, so only this
 * thread touches them after start().  Time inside the instruments is the
 * sample count divided by F_s; the wall clock here only decides when the
 * thread wakes up.
 *
 * DESIGN LORE: The thread sleeps IDLE_PERIOD when the queue is empty.  At
 * 5 ms it renders far more often than NFR-3 and NFR-16 ask (one frame per
 * 50 ms of signal for the oscilloscope), and the queue holds
 * CAPTURE_QUEUE_SECONDS, a hundred times that period.
 */
class instrument_worker {
 public:
  /// Frames popped from the queue per step.
  static constexpr std::size_t DEFAULT_CHUNK_FRAMES = 2048;
  /// Sleep of the thread when the queue is empty.
  static constexpr std::chrono::milliseconds IDLE_PERIOD{5};

  /**
   * @param queue         Queue filled by acquisition::output_tap.
   * @param instruments   The instruments to feed; none may be null.
   * @param chunk_frames  Frames popped per step; at least 1.
   * @throws std::invalid_argument if a part is missing.
   */
  instrument_worker(std::shared_ptr<acquisition::frame_queue> queue,
                    instrument_set instruments,
                    std::size_t chunk_frames = DEFAULT_CHUNK_FRAMES);

  /// @brief Stops the thread.
  ~instrument_worker();

  instrument_worker(const instrument_worker&) = delete;
  instrument_worker& operator=(const instrument_worker&) = delete;

  /**
   * @brief Prepares the instruments for @p sample_rate, gives them their
   *        default settings and starts the thread.  No-op if running.
   */
  void start(double sample_rate);

  /// @brief Stops the thread and waits for it.  Idempotent.
  void stop() noexcept;

  /// @brief Whether the thread is running.
  [[nodiscard]] bool running() const noexcept {
    return thread_.joinable();
  }

  /// @brief Frames delivered to the instruments since start().  Thread safe.
  [[nodiscard]] std::size_t processed_frames() const noexcept {
    return processed_.load(std::memory_order_relaxed);
  }

 private:
  /// Body of the thread.
  void run();

  /// Moves the queued frames into the instruments; returns how many.
  std::size_t drain();

  /// Asks every instrument for its current frame.
  void render();

  std::shared_ptr<acquisition::frame_queue> queue_;
  instrument_set instruments_;
  std::vector<float> chunk_a_;
  std::vector<float> chunk_b_;
  // Latest frames; M5 hands them over to the GUI.
  instruments::scope_frame scope_frame_;
  instruments::spectrum_frame spectrum_frame_;
  std::vector<instruments::spectrogram_column> columns_;
  std::thread thread_;
  std::atomic<bool> stop_requested_{false};
  std::atomic<std::size_t> processed_{0};
};

}  // namespace app

#endif  // APP_INSTRUMENT_WORKER_H