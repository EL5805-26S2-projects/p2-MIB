/* Hilo de los instrumentos: vacía la cola de cuadros {A, B}, entrega las
 * muestras a los tres instrumentos y les pide sus cuadros.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos no pueden crear hilos (CON-3) ni correr en
 * el hilo de audio (NFR-1); la aplicación les da este hilo propio.
 */

/**
 * @file instrument_worker.cpp
 * @brief Implementation of the instrument thread.
 */

#include "app/instrument_worker.h"

#include <span>
#include <stdexcept>
#include <utility>

namespace app {

namespace {

/// Steps of drain() between two renders, so a long backlog still renders.
constexpr std::size_t MAX_CHUNKS_PER_RENDER = 8;

}  // namespace

instrument_worker::instrument_worker(
    std::shared_ptr<acquisition::frame_queue> queue, instrument_set instruments,
    std::size_t chunk_frames)
    : queue_(std::move(queue)),
      instruments_(std::move(instruments)),
      chunk_a_(chunk_frames),
      chunk_b_(chunk_frames) {
  if (!queue_ || !instruments_.oscilloscope || !instruments_.analyzer ||
      !instruments_.spectrogram) {
    throw std::invalid_argument(
        "instrument_worker: missing queue or instrument");
  }
  if (chunk_frames == 0) {
    throw std::invalid_argument("instrument_worker: empty chunk");
  }
}

instrument_worker::~instrument_worker() {
  stop();
}

void instrument_worker::start(double sample_rate) {
  if (running()) {
    return;
  }
  instruments_.oscilloscope->prepare(sample_rate);
  instruments_.analyzer->prepare(sample_rate);
  instruments_.spectrogram->prepare(sample_rate);
  instruments_.oscilloscope->configure(instruments::scope_settings{});
  instruments_.analyzer->configure(instruments::spectrum_settings{});
  instruments_.spectrogram->configure(instruments::spectrogram_settings{});

  processed_.store(0, std::memory_order_relaxed);
  stop_requested_.store(false, std::memory_order_relaxed);
  thread_ = std::thread(&instrument_worker::run, this);
}

void instrument_worker::stop() noexcept {
  stop_requested_.store(true, std::memory_order_relaxed);
  if (thread_.joinable()) {
    thread_.join();
  }
}

void instrument_worker::run() {
  while (!stop_requested_.load(std::memory_order_relaxed)) {
    if (drain() > 0) {
      render();
    } else {
      std::this_thread::sleep_for(IDLE_PERIOD);
    }
  }
}

std::size_t instrument_worker::drain() {
  std::size_t total = 0;
  for (std::size_t step = 0; step < MAX_CHUNKS_PER_RENDER; ++step) {
    const std::size_t frames = queue_->pop(chunk_a_, chunk_b_);
    if (frames == 0) {
      break;
    }
    const std::span<const float> a(chunk_a_.data(), frames);
    const std::span<const float> b(chunk_b_.data(), frames);
    instruments_.oscilloscope->push(a, b);
    instruments_.analyzer->push(a, b);
    instruments_.spectrogram->push(a, b);
    total += frames;
  }
  processed_.fetch_add(total, std::memory_order_relaxed);
  return total;
}

void instrument_worker::render() {
  instruments_.oscilloscope->render(scope_frame_);
  instruments_.analyzer->render(spectrum_frame_);
  instruments_.spectrogram->render(columns_);
}

}  // namespace app