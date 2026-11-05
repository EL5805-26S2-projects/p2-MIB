/**
 * @file stream_resampler.h
 * @brief Band-limited streaming resampler with exact rate conversion.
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

#ifndef STREAM_RESAMPLER_H
#define STREAM_RESAMPLER_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class stream_resampler
 * @brief Converts a mono stream from one sampling rate to another, in
 *        pieces of any size, without drift.
 *
 * @details
 * Native frames go in with @c push() and output samples come out with
 * @c pull(); @c finish() declares the end of the input, after which the
 * remaining outputs drain.  A stream of T native frames at rate f_in
 * yields exactly ceil(T f_out / f_in) output samples.  With equal rates
 * the output is a bit-exact copy of the input.
 *
 * DESIGN LORE: The position of output sample n in the input is
 * n f_in / f_out, kept as an exact integer fraction, so rounding never
 * accumulates: the previous reader restarted its position at every
 * block and drifted by 0.3 % between 44.1 and 48 kHz.  Each output is a
 * windowed-sinc interpolation (Kaiser window, about 80 dB of stop-band
 * attenuation) whose cut-off is the lower of both Nyquist frequencies,
 * so downsampling does not alias.  The kernel is tabulated for PHASES
 * fractional positions and interpolated linearly between them.  When
 * the stream is measured, as in system identification, this filter is
 * part of the measured path whenever the rates differ.
 *
 * Not real-time safe: @c configure() allocates.  @c push(), @c pull()
 * and @c finish() do not allocate.
 */
class stream_resampler {
 public:
  /// Length of the interpolation kernel, in native frames.
  static constexpr std::size_t TAPS = 128;
  /// Fractional positions at which the kernel is tabulated.
  static constexpr std::size_t PHASES = 512;

  /**
   * @brief Prepares a new stream from @p in_rate to @p out_rate whose
   *        input arrives in pushes of up to @p max_chunk frames.
   */
  void configure(std::size_t in_rate, std::size_t out_rate,
                 std::size_t max_chunk);

  /// @brief Native frames that @c push() can take now.
  [[nodiscard]] std::size_t free_input() const noexcept {
    return fifo_.size() - fill_;
  }

  /// @brief Appends native frames.  @return How many fitted.
  std::size_t push(std::span<const float> frames) noexcept;

  /// @brief Declares that no more input follows.
  void finish() noexcept;

  /**
   * @brief Writes as many output samples as the input allows.
   * @return Samples written; fewer than @p out.size() means more input is
   *         needed, or, after @c finish(), that the stream is over.
   */
  std::size_t pull(std::span<float> out) noexcept;

  /// @brief Whether @c finish() was called and every output was pulled.
  [[nodiscard]] bool exhausted() const noexcept {
    return finished_ && produced_ >= total_outputs();
  }

 private:
  [[nodiscard]] bool identity() const noexcept {
    return in_rate_ == out_rate_;
  }
  /// Outputs a finished stream yields: ceil(received f_out / f_in).
  [[nodiscard]] std::uint64_t total_outputs() const noexcept {
    return (received_ * out_rate_ + in_rate_ - 1) / in_rate_;
  }
  /// Native frame at absolute index @p index; zero beyond the input.
  [[nodiscard]] float frame(std::int64_t index) const noexcept;
  /// Drops the frames no future output needs.
  void compact() noexcept;

  std::uint64_t in_rate_{1};
  std::uint64_t out_rate_{1};
  std::vector<float> kernel_;  ///< (PHASES + 1) rows of TAPS weights
  std::vector<float> fifo_;    ///< Native frames; fifo_[0] is base_
  std::size_t fill_{0};        ///< Frames held in fifo_
  std::int64_t base_{0};       ///< Absolute index of fifo_[0]
  std::uint64_t produced_{0};  ///< Output samples pulled so far
  std::uint64_t received_{0};  ///< Native frames pushed so far
  bool finished_{false};
};

}  // namespace dsp

#endif  // STREAM_RESAMPLER_H
