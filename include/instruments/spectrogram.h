/**
 * @file spectrogram.h
 * @brief Interface of the two-channel spectrogram.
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

#ifndef INSTRUMENTS_SPECTROGRAM_H
#define INSTRUMENTS_SPECTROGRAM_H

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "instruments/instrument_types.h"
#include "instruments/spectrum_analyzer.h"

namespace instruments {

/**
 * @brief Everything the user sets on the spectrogram that changes what
 *        it computes.
 *
 * DESIGN LORE: The visible time span, the colour map and the range of
 * the colour scale only change how the GUI draws the columns, so they
 * are not here: columns always carry linear magnitudes.
 */
struct spectrogram_settings {
  /// Points of the frequency axis (P): the GUI's height in pixels.
  std::size_t width = DEFAULT_WIDTH;
  /// Lower end of the frequency axis, F_1, in Hz.
  double low_frequency = 0.0;
  /// Upper end of the frequency axis, F_2, in Hz.
  double high_frequency = DEFAULT_HIGH_FREQUENCY;
  frequency_axis axis = frequency_axis::linear;
  /// Channels whose columns are computed.
  std::array<bool, CHANNEL_COUNT> visible{true, false};
  /// Duration of the analysed window, T_w, in seconds.
  double window_seconds = 0.04;
  /// Overlap of consecutive windows, in [0, 0.9].
  double overlap = 0.75;
};

/**
 * @brief One column of the spectrogram.
 *
 * Its magnitudes lie on the points of the frequency axis, uniformly
 * spaced on the chosen scale from the lower to the upper end, both
 * included, like the points of a spectrum_frame.
 */
struct spectrogram_column {
  /// Instant of the column: the centre of its window, in seconds since
  /// prepare().
  double time = 0.0;
  /// Linear magnitude (amplitude in FS) at each point, per channel;
  /// empty for a channel that is not visible.
  std::array<std::vector<float>, CHANNEL_COUNT> magnitudes;
};

/**
 * @class spectrogram
 * @brief Abstract interface of the two-channel spectrogram.
 *
 * Call order: prepare() once, then configure(), push() and render() in
 * any order and as often as needed.
 *
 * DESIGN LORE: Synchronous and not thread safe, like the other
 * instruments, and for the same reasons (see instruments::oscilloscope).
 * The resolution belongs to the instrument: how fine a window of T_w
 * seconds resolves depends on how the group computes it, so the
 * instrument says it, and the GUI shows it.
 */
class spectrogram {
 public:
  virtual ~spectrogram() = default;

  /**
   * @brief Sets the sampling rate of the signals that push() will
   *        deliver, and discards any signal received before.
   * @param sample_rate  Sampling rate F_s, in Hz.
   */
  virtual void prepare(double sample_rate) = 0;

  /// @brief Applies @p settings from now on (takes a copy).
  virtual void configure(const spectrogram_settings& settings) = 0;

  /**
   * @brief Delivers the next samples of both channels.
   *
   * @p a and @p b hold the same number of samples, consecutive with
   * those of the previous call; any number, zero included.
   */
  virtual void push(std::span<const float> a, std::span<const float> b) = 0;

  /**
   * @brief Replaces the contents of @p columns with the columns completed
   *        since the previous call, oldest first.
   * @return The number of columns, maybe zero.
   */
  virtual std::size_t render(std::vector<spectrogram_column>& columns) = 0;

  /// @brief Resolution, in Hz, of a window of @p window_seconds.
  [[nodiscard]] virtual double resolution_of(double window_seconds) const = 0;

  /// @brief Window, in seconds, that resolves @p resolution_hz.
  [[nodiscard]] virtual double window_of(double resolution_hz) const = 0;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SPECTROGRAM_H
