/* Etapas de captura de los canales A (entrada de la ruta) y B (salida de la
 * ruta) que llevan ambos canales, alineados, a la cola de cuadros.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El código base no da ningún tap; como el pipeline procesa el
 * mismo bloque etapa por etapa en el hilo de audio, una etapa al inicio y
 * otra al final ven A y B del mismo instante sin copias entre hilos.
 */

/**
 * @file capture_taps.cpp
 * @brief Implementation of the channel A and channel B capture stages.
 */

#include "acquisition/capture_taps.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace acquisition {

namespace {

/// Copies @p in to @p out unless they are the same buffer.
void pass_through(std::span<const float> in, std::span<float> out) noexcept {
  if (in.data() != out.data()) {
    std::memcpy(out.data(), in.data(), in.size_bytes());
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// input_tap
// ---------------------------------------------------------------------------

void input_tap::on_prepare(std::size_t /*sample_rate*/,
                           std::size_t max_block_size) {
  block_.assign(max_block_size, 0.0f);
  frames_ = 0;
}

void input_tap::process(std::span<const float> in, std::span<float> out) {
  pass_through(in, out);
  // The block size is constant after prepare(), so the copy always fits;
  // min() only guards against a misuse.
  frames_ = std::min(in.size(), block_.size());
  std::memcpy(block_.data(), in.data(), frames_ * sizeof(float));
}

void input_tap::reset() {}

std::span<const float> input_tap::block() const noexcept {
  return {block_.data(), frames_};
}

// ---------------------------------------------------------------------------
// output_tap
// ---------------------------------------------------------------------------

output_tap::output_tap(std::shared_ptr<const input_tap> channel_a,
                       std::shared_ptr<frame_queue> queue, double queue_seconds)
    : channel_a_(std::move(channel_a)),
      queue_(std::move(queue)),
      queue_seconds_(queue_seconds) {
  if (!channel_a_ || !queue_) {
    throw std::invalid_argument("output_tap: missing input_tap or queue");
  }
  if (!(queue_seconds_ > 0.0)) {
    throw std::invalid_argument("output_tap: queue length must be positive");
  }
}

void output_tap::on_prepare(std::size_t sample_rate,
                            std::size_t max_block_size) {
  const auto frames = static_cast<std::size_t>(
      std::ceil(queue_seconds_ * static_cast<double>(sample_rate)));
  // At least two blocks, so a single block always fits in an empty queue.
  queue_->reserve(std::max(frames, 2 * max_block_size));
}

void output_tap::process(std::span<const float> in, std::span<float> out) {
  pass_through(in, out);
  // A rejected block is counted by the queue (dropped_frames()); the audio
  // thread never waits for the consumer.
  queue_->push(channel_a_->block(), in);
}

void output_tap::reset() {}

}  // namespace acquisition