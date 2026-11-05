/**
 * @file stream_resampler.cpp
 * @brief Implementation of the band-limited streaming resampler.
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

#include "core/stream_resampler.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace dsp {

namespace {

/// Kaiser window shape for about 80 dB of stop-band attenuation:
/// beta = 0.1102 (A - 8.7) with A = 80.
constexpr double KAISER_BETA = 7.857;

/// Half the kernel: taps reach HALF - 1 frames back and HALF ahead.
constexpr std::int64_t HALF =
    static_cast<std::int64_t>(stream_resampler::TAPS / 2);

/// Normalized sinc, sin(pi x) / (pi x).
double sinc(double x) {
  if (x == 0.0) {
    return 1.0;
  }
  const double px = std::numbers::pi * x;
  return std::sin(px) / px;
}

/// Kaiser window at @p u in [-1, 1], unnormalized: the caller divides by
/// its value at u = 0, I0(beta), computed once.
double kaiser(double u) {
  if (std::abs(u) >= 1.0) {
    return 0.0;
  }
  return std::cyl_bessel_i(0.0, KAISER_BETA * std::sqrt(1.0 - u * u));
}

}  // namespace

void stream_resampler::configure(std::size_t in_rate, std::size_t out_rate,
                                 std::size_t max_chunk) {
  in_rate_ = in_rate;
  out_rate_ = out_rate;
  fifo_.assign(max_chunk + 3 * TAPS, 0.0f);
  produced_ = 0;
  received_ = 0;
  finished_ = false;
  if (identity()) {
    kernel_.clear();
    fill_ = 0;
    base_ = 0;
    return;
  }

  // Cut-off in cycles per native frame: the lower Nyquist frequency.
  const double cutoff = 0.5 * std::min(1.0, static_cast<double>(out_rate) /
                                                static_cast<double>(in_rate));
  const double window_peak = std::cyl_bessel_i(0.0, KAISER_BETA);
  kernel_.assign((PHASES + 1) * TAPS, 0.0f);
  for (std::size_t p = 0; p <= PHASES; ++p) {
    const double frac = static_cast<double>(p) / static_cast<double>(PHASES);
    for (std::size_t j = 0; j < TAPS; ++j) {
      const double t =
          static_cast<double>(j) - static_cast<double>(HALF) + 1.0 - frac;
      kernel_[p * TAPS + j] = static_cast<float>(
          2.0 * cutoff * sinc(2.0 * cutoff * t) *
          kaiser(t / static_cast<double>(HALF)) / window_peak);
    }
  }
  // The first output needs HALF - 1 frames before the stream: silence.
  fill_ = static_cast<std::size_t>(HALF - 1);
  std::fill(fifo_.begin(), fifo_.begin() + HALF - 1, 0.0f);
  base_ = -(HALF - 1);
}

std::size_t stream_resampler::push(std::span<const float> frames) noexcept {
  const std::size_t n = std::min(free_input(), frames.size());
  std::copy_n(frames.begin(), n, fifo_.begin() + static_cast<long>(fill_));
  fill_ += n;
  received_ += n;
  return n;
}

void stream_resampler::finish() noexcept {
  finished_ = true;
}

float stream_resampler::frame(std::int64_t index) const noexcept {
  const std::int64_t offset = index - base_;
  if (offset < 0 || offset >= static_cast<std::int64_t>(fill_)) {
    return 0.0f;  // before the stream, or beyond its end once finished
  }
  return fifo_[static_cast<std::size_t>(offset)];
}

std::size_t stream_resampler::pull(std::span<float> out) noexcept {
  const std::int64_t end = base_ + static_cast<std::int64_t>(fill_);
  std::size_t count = 0;
  while (count < out.size()) {
    if (finished_ && produced_ >= total_outputs()) {
      break;
    }
    if (identity()) {
      const auto index = static_cast<std::int64_t>(produced_);
      if (index >= end) {
        break;
      }
      out[count] = frame(index);
    } else {
      // Exact position n f_in / f_out = index + rem / f_out.
      const std::uint64_t position = produced_ * in_rate_;
      const auto index = static_cast<std::int64_t>(position / out_rate_);
      const std::uint64_t rem = position % out_rate_;
      if (!finished_ && index + HALF >= end) {
        break;  // the kernel would reach frames not pushed yet
      }
      const std::uint64_t scaled = rem * PHASES;
      const std::size_t row = static_cast<std::size_t>(scaled / out_rate_);
      const auto mix = static_cast<float>(scaled % out_rate_) /
                       static_cast<float>(out_rate_);
      const float* lower = kernel_.data() + row * TAPS;
      const float* upper = lower + TAPS;
      const std::int64_t first = index - HALF + 1;
      double acc = 0.0;
      for (std::size_t j = 0; j < TAPS; ++j) {
        const float weight = lower[j] + mix * (upper[j] - lower[j]);
        acc += static_cast<double>(weight) *
               static_cast<double>(frame(first + static_cast<std::int64_t>(j)));
      }
      out[count] = static_cast<float>(acc);
    }
    ++produced_;
    ++count;
  }
  compact();
  return count;
}

void stream_resampler::compact() noexcept {
  const std::int64_t lowest =
      identity() ? static_cast<std::int64_t>(produced_)
                 : static_cast<std::int64_t>(produced_ * in_rate_ / out_rate_) -
                       HALF + 1;
  const std::int64_t drop =
      std::min<std::int64_t>(lowest - base_, static_cast<std::int64_t>(fill_));
  if (drop <= 0) {
    return;
  }
  const auto n = static_cast<std::size_t>(drop);
  std::copy(fifo_.begin() + static_cast<long>(n),
            fifo_.begin() + static_cast<long>(fill_), fifo_.begin());
  fill_ -= n;
  base_ += drop;
}

}  // namespace dsp
