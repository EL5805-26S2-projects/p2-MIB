/**
 * @file spsc_sample_queue.cpp
 * @brief Implementation of the lossless sample queue.
 * @version v0.1.0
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

#include "core/spsc_sample_queue.h"

#include <algorithm>

namespace dsp {

spsc_sample_queue::spsc_sample_queue(std::size_t capacity)
    : storage_(capacity + 1, 0.0f) {}

std::size_t spsc_sample_queue::push(std::span<const float> samples) noexcept {
  const std::size_t slots = storage_.size();
  const std::size_t write = write_.load(std::memory_order_relaxed);
  const std::size_t read = read_.load(std::memory_order_acquire);
  const std::size_t free = (read + slots - write - 1) % slots;
  const std::size_t n = std::min(free, samples.size());
  for (std::size_t i = 0; i < n; ++i) {
    storage_[(write + i) % slots] = samples[i];
  }
  write_.store((write + n) % slots, std::memory_order_release);
  return n;
}

std::size_t spsc_sample_queue::pop(std::span<float> dest) noexcept {
  const std::size_t slots = storage_.size();
  const std::size_t read = read_.load(std::memory_order_relaxed);
  const std::size_t write = write_.load(std::memory_order_acquire);
  const std::size_t used = (write + slots - read) % slots;
  const std::size_t n = std::min(used, dest.size());
  for (std::size_t i = 0; i < n; ++i) {
    dest[i] = storage_[(read + i) % slots];
  }
  read_.store((read + n) % slots, std::memory_order_release);
  return n;
}

}  // namespace dsp
