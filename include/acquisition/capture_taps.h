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
 * @file capture_taps.h
 * @brief Pipeline stages that capture channel A and channel B.
 */

#ifndef ACQUISITION_CAPTURE_TAPS_H
#define ACQUISITION_CAPTURE_TAPS_H

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "acquisition/frame_queue.h"
#include "core/audio_processor.h"

namespace acquisition {

/// @brief Length of the frame queue, in seconds of audio.
///
/// DESIGN LORE: The instrument thread drains the queue every few
/// milliseconds; half a second absorbs any stall of that thread (a slow
/// render, the scheduler) without dropping a block.
inline constexpr double CAPTURE_QUEUE_SECONDS = 0.5;

/**
 * @class input_tap
 * @brief First stage of the pipeline: passes its input through and keeps a
 *        copy of the block as channel A.
 *
 * The copy stays valid until the next process() call, so the output_tap
 * at the end of the same pipeline reads the A block of the same callback.
 */
class input_tap final : public dsp::audio_processor<float> {
 public:
  /// @brief Copies @p in to @p out and keeps it as channel A.  RT safe.
  void process(std::span<const float> in, std::span<float> out) override;

  /// @brief Nothing to clear: the block is replaced on every call.
  void reset() override;

  /// @brief Channel A of the last processed block.
  [[nodiscard]] std::span<const float> block() const noexcept;

 protected:
  /// @brief Allocates the copy of one block.
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  std::vector<float> block_;
  std::size_t frames_ = 0;
};

/**
 * @class output_tap
 * @brief Last stage of the pipeline: passes its input through and queues
 *        it as channel B together with channel A of the same block.
 */
class output_tap final : public dsp::audio_processor<float> {
 public:
  /**
   * @param channel_a      The input_tap at the start of the same pipeline.
   * @param queue          Queue towards the instrument thread.
   * @param queue_seconds  Capacity of @p queue, in seconds of audio.
   */
  output_tap(std::shared_ptr<const input_tap> channel_a,
             std::shared_ptr<frame_queue> queue,
             double queue_seconds = CAPTURE_QUEUE_SECONDS);

  /// @brief Copies @p in to @p out and queues {A, B}.  RT safe.
  void process(std::span<const float> in, std::span<float> out) override;

  /// @brief Nothing to clear.
  void reset() override;

 protected:
  /// @brief Sizes the queue for @c queue_seconds at @p sample_rate.
  void on_prepare(std::size_t sample_rate, std::size_t max_block_size) override;

 private:
  std::shared_ptr<const input_tap> channel_a_;
  std::shared_ptr<frame_queue> queue_;
  double queue_seconds_;
};

}  // namespace acquisition

#endif  // ACQUISITION_CAPTURE_TAPS_H