/* Cola SPSC sin pérdidas de cuadros {A, B} entre el hilo de audio y el hilo
 * de los instrumentos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: dsp::spsc_sample_queue acepta pushes parciales y no informa el
 * espacio libre, lo que desalinearía A y B; esta cola acepta o rechaza el
 * bloque completo de ambos canales (NFR-2).
 */

/**
 * @file frame_queue.h
 * @brief Lock-free single-producer single-consumer queue of {A, B} frames.
 */

#ifndef ACQUISITION_FRAME_QUEUE_H
#define ACQUISITION_FRAME_QUEUE_H

#include <atomic>
#include <cstddef>
#include <span>
#include <vector>

/**
 * @namespace acquisition
 * @brief How the samples of channels A and B leave the audio thread.
 */
namespace acquisition {

/**
 * @class frame_queue
 * @brief Preallocated FIFO of sample pairs {a[n], b[n]} between exactly one
 *        producer thread and one consumer thread.
 *
 * @details
 * A frame is the pair of samples of both channels at the same instant.
 * push() takes a whole block of both channels or nothing at all, so the
 * consumer always receives A and B aligned and in order (NFR-2); a block
 * that does not fit is counted in dropped_frames() instead of being split.
 * push() and pop() are wait-free and allocation-free, so the producer may
 * be the real-time audio thread.
 *
 * DESIGN LORE: Each side publishes its index with release and reads the
 * other's with acquire (the same scheme as dsp::spsc_sample_queue), so the
 * samples written before an index update are visible to whoever observes
 * that update.  One slot stays empty so that a full and an empty queue
 * differ.
 */
class frame_queue {
 public:
  /// @brief An empty queue; call reserve() before use.
  frame_queue() = default;

  /// @brief Allocates room for @p capacity_frames frames.  Not RT safe.
  explicit frame_queue(std::size_t capacity_frames);

  frame_queue(const frame_queue&) = delete;
  frame_queue& operator=(const frame_queue&) = delete;

  /**
   * @brief Allocates room for @p capacity_frames frames and empties the
   *        queue.
   *
   * Not real-time safe, and only allowed while neither side uses the
   * queue (before the audio and the instrument threads start).
   */
  void reserve(std::size_t capacity_frames);

  /**
   * @brief Appends the block {a, b} if all of it fits.  Producer only.
   *
   * @pre @p a and @p b have the same size.
   * @return True if the block was queued; false if it was dropped (it
   *         did not fit, or the sizes differ), and then nothing was
   *         queued.
   */
  bool push(std::span<const float> a, std::span<const float> b) noexcept;

  /**
   * @brief Moves the oldest frames into @p a and @p b.  Consumer only.
   * @return Number of frames moved: at most min(a.size(), b.size()).
   */
  std::size_t pop(std::span<float> a, std::span<float> b) noexcept;

  /// @brief Maximum number of frames the queue holds.
  [[nodiscard]] std::size_t capacity() const noexcept {
    return slots_ == 0 ? 0 : slots_ - 1;
  }

  /// @brief Frames waiting to be popped (a snapshot).
  [[nodiscard]] std::size_t size() const noexcept;

  /// @brief Frames dropped by push() since reserve().  Thread safe.
  [[nodiscard]] std::size_t dropped_frames() const noexcept {
    return dropped_.load(std::memory_order_relaxed);
  }

 private:
  /// Samples of channel A and B; one slot more than the capacity.
  std::vector<float> a_;
  std::vector<float> b_;
  std::size_t slots_ = 0;
  /// Next slot to read; written only by the consumer.
  std::atomic<std::size_t> read_{0};
  /// Next slot to write; written only by the producer.
  std::atomic<std::size_t> write_{0};
  std::atomic<std::size_t> dropped_{0};
};

}  // namespace acquisition

#endif  // ACQUISITION_FRAME_QUEUE_H