/**
 * @file spsc_sample_queue.h
 * @brief Lossless single-producer single-consumer queue of float samples.
 * @version v0.1.2
 *
 * Copyright (C) 2026  Pablo Alvarado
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

#ifndef SPSC_SAMPLE_QUEUE_H
#define SPSC_SAMPLE_QUEUE_H

#include <atomic>
#include <cstddef>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class spsc_sample_queue
 * @brief Preallocated, lock-free FIFO of float samples between exactly one
 *        producer thread and one consumer thread.
 *
 * @details
 * Unlike @c prealloc_ringbuffer, it never overwrites:
 * when full, @c push() takes only what fits and reports how much that
 * was, so the producer can count losses.  Both @c push() and @c pop()
 * are wait-free and allocation-free, so either side may be a real-time
 * audio thread.
 *
 * DESIGN LORE: It was written to carry the output of the pipeline to a
 * file without losing samples (the recorder of Homework 3, no longer in
 * this code base).  The memory order is the
 * classic one: each side publishes its index with release and reads the
 * other side's index with acquire, so the samples written before an
 * index update are visible to whoever observes that update.
 */
class spsc_sample_queue {
 public:
  /// @brief Allocates room for @p capacity samples.  Not real-time safe.
  explicit spsc_sample_queue(std::size_t capacity);

  /**
   * @brief Appends as many samples of @p samples as fit.  Producer only.
   * @return Number of samples appended (less than requested if full).
   */
  std::size_t push(std::span<const float> samples) noexcept;

  /**
   * @brief Moves the oldest samples into @p dest.  Consumer only.
   * @return Number of samples moved (0 if the queue is empty).
   */
  std::size_t pop(std::span<float> dest) noexcept;

  /// @brief Maximum number of samples the queue holds.
  [[nodiscard]] std::size_t capacity() const noexcept {
    return storage_.size() - 1;
  }

 private:
  /// One slot more than the capacity, so full and empty differ.
  std::vector<float> storage_;
  /// Next slot to read; written only by the consumer.
  std::atomic<std::size_t> read_{0};
  /// Next slot to write; written only by the producer.
  std::atomic<std::size_t> write_{0};
};

}  // namespace dsp

#endif  // SPSC_SAMPLE_QUEUE_H
