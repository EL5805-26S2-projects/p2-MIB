/* Hilo de los instrumentos: vacía la cola de cuadros {A, B}, entrega las
 * muestras a los tres instrumentos y les pide sus cuadros.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos no pueden crear hilos (CON-3) ni correr en
 * el hilo de audio (NFR-1); la aplicación les da este hilo propio.
 *
 * Modificación: enlace opcional con la GUI para el osciloscopio.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Aplicar la configuración y las órdenes de la GUI y publicar
 * los cuadros del osciloscopio sin que la GUI toque el instrumento
 * (M1-07).
 *
 * Modificación: enlace opcional con la GUI para el analizador.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: Lo mismo para el analizador de espectro, con
 * app::instrument_link (#27, M2-06).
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
    std::size_t chunk_frames, std::shared_ptr<scope_link> link,
    std::shared_ptr<spectrum_link> analyzer_link)
    : queue_(std::move(queue)),
      instruments_(std::move(instruments)),
      scope_link_(std::move(link)),
      analyzer_link_(std::move(analyzer_link)),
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

/**
 * @brief Body of the instrument thread.
 *
 * @details
 * Each step: apply what the GUI asked for the oscilloscope and the
 * analyzer, move the
 * queued samples into the instruments, and render if there was new signal
 * or a request (a new scale must be drawn even if no sample arrived, e.g.
 * with the oscilloscope stopped).  With nothing to do, sleep IDLE_PERIOD.
 */
void instrument_worker::run() {
  while (!stop_requested_.load(std::memory_order_relaxed)) {
    // Both run: || would skip the analyzer when the scope had requests.
    const bool scope_requested = apply_scope_requests();
    const bool analyzer_requested = apply_analyzer_requests();
    const bool requested = scope_requested || analyzer_requested;
    if (drain() > 0 || requested) {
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

/**
 * @brief Asks every instrument for its frame.
 *
 * @details
 * With a link, the oscilloscope (and likewise the analyzer) renders
 * straight into the link's writer slot, and the frame is published only
 * when render() reports a new one;
 * the GUI then picks it up on its own timer.  Without a link the frame
 * stays in the worker.
 */
void instrument_worker::render() {
  if (scope_link_) {
    if (instruments_.oscilloscope->render(scope_link_->frame_slot())) {
      scope_link_->publish_frame();
    }
  } else {
    instruments_.oscilloscope->render(scope_frame_);
  }
  if (analyzer_link_) {
    if (instruments_.analyzer->render(analyzer_link_->frame_slot())) {
      analyzer_link_->publish_frame();
    }
  } else {
    instruments_.analyzer->render(spectrum_frame_);
  }
  instruments_.spectrogram->render(columns_);
}

/**
 * @brief Applies the GUI's requests for the oscilloscope.
 *
 * @details
 * Runs on the instrument thread, the only one allowed to call the
 * oscilloscope.  Order: settings first (a rearm or autoscale refers to the
 * newest settings), then rearm, then autoscale, whose proposal goes back
 * to the GUI through the link (the GUI decides whether to apply it).
 *
 * @return True if anything was requested, so a frame may need drawing.
 */
bool instrument_worker::apply_scope_requests() {
  if (!scope_link_) {
    return false;
  }
  bool requested = false;
  if (scope_link_->take_settings(scope_settings_)) {
    instruments_.oscilloscope->configure(scope_settings_);
    requested = true;
  }
  if (scope_link_->take_rearm()) {
    instruments_.oscilloscope->rearm();
    requested = true;
  }
  if (scope_link_->take_autoscale_request()) {
    scope_link_->publish_autoscale(instruments_.oscilloscope->autoscale());
    requested = true;
  }
  return requested;
}

/**
 * @brief Applies the settings and the rearm order the GUI left for the
 *        analyzer.
 * @return True if there was any, so the next frame shows it at once.
 */
bool instrument_worker::apply_analyzer_requests() {
  if (!analyzer_link_) {
    return false;
  }
  bool requested = false;
  if (analyzer_link_->take_settings(analyzer_settings_)) {
    instruments_.analyzer->configure(analyzer_settings_);
    requested = true;
  }
  if (analyzer_link_->take_rearm()) {
    instruments_.analyzer->rearm();
    requested = true;
  }
  return requested;
}

}  // namespace app