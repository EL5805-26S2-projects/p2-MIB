/**
 * @file spectrum_analyzer.h
 * @brief Interface of the two-channel spectrum analyzer.
 * @version v0.2.0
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

#ifndef INSTRUMENTS_SPECTRUM_ANALYZER_H
#define INSTRUMENTS_SPECTRUM_ANALYZER_H

#include <cstddef>
#include <span>
#include <vector>

#include "instruments/instrument_types.h"

namespace instruments {

/// @brief Upper end of the view a settings object asks for when nobody
///        chooses, in Hz (below F_s/2 for the usual sampling rates).
inline constexpr double DEFAULT_HIGH_FREQUENCY = 20000.0;

/**
 * @brief What the analyzer measures: X, the spectrum of channel A; Y,
 *        the spectrum of channel B; both X and Y at once; or H = Y/X,
 *        the frequency response of the processing path.
 */
enum class spectrum_quantity { input, output, both, response };

/// @brief Scale of the frequency axis.
enum class frequency_axis { linear, logarithmic };

/**
 * @brief How the analyzer uses its trigger.
 *
 * - @c off: frames do not wait for any event.
 * - @c normal: each frame is computed only from samples after a trigger
 *   event.
 * - @c single: as normal, and the first triggered frame stays until
 *   rearm().
 */
enum class spectrum_trigger_mode { off, normal, single };

/**
 * @brief Everything the user sets on the analyzer that changes what it
 *        measures.
 *
 * DESIGN LORE: The magnitude scale (linear or dB) only changes how the
 * GUI draws a frame, so it is not here: frames always carry linear
 * magnitudes (see spectrum_point).
 */
struct spectrum_settings {
  /// Points of the frequency axis (P): the GUI's width in pixels.
  std::size_t width = DEFAULT_WIDTH;
  spectrum_quantity quantity = spectrum_quantity::input;
  /// Lower end of the view, F_1, in Hz.
  double low_frequency = 0.0;
  /// Upper end of the view, F_2, in Hz.
  double high_frequency = DEFAULT_HIGH_FREQUENCY;
  frequency_axis axis = frequency_axis::linear;
  spectrum_trigger_mode trigger_mode = spectrum_trigger_mode::off;
  trigger_condition trigger;
};

/// @brief One point of the frequency axis.
struct spectrum_point {
  double frequency;  ///< Hz.
  /// Linear magnitude: amplitude in FS for X and Y, gain for H.
  float magnitude;
  /// Degrees in (-180, 180]; meaningful only if the frame says so.
  float phase;
};

/**
 * @brief What the analyzer hands over to be drawn.
 *
 * It has @c width points, uniformly spaced on the scale of the chosen
 * axis, from the lower to the upper end of the view, both included.
 * With spectrum_quantity::both, @c points holds X and @c output_points
 * holds Y, on the same points of the axis; with any other quantity
 * @c output_points is empty.
 */
struct spectrum_frame {
  std::vector<spectrum_point> points;
  /// Y, when the quantity is spectrum_quantity::both.
  std::vector<spectrum_point> output_points;
  /// False when the phases mean nothing (X and Y without trigger).
  bool phase_valid = false;
  /// True when the frame was computed after a trigger event.
  bool triggered = false;
};

/**
 * @class spectrum_analyzer
 * @brief Abstract interface of the two-channel spectrum analyzer.
 *
 * Call order: prepare() once, then configure(), push() and render() in
 * any order and as often as needed.
 *
 * DESIGN LORE: Synchronous and not thread safe, like the oscilloscope,
 * and for the same reasons (see instruments::oscilloscope).
 */
class spectrum_analyzer {
 public:
  virtual ~spectrum_analyzer() = default;

  /**
   * @brief Sets the sampling rate of the signals that push() will
   *        deliver, and discards any signal received before.
   * @param sample_rate  Sampling rate F_s, in Hz.
   */
  virtual void prepare(double sample_rate) = 0;

  /// @brief Applies @p settings from now on (takes a copy).
  virtual void configure(const spectrum_settings& settings) = 0;

  /**
   * @brief Delivers the next samples of both channels.
   *
   * @p a and @p b hold the same number of samples, consecutive with
   * those of the previous call; any number, zero included.
   */
  virtual void push(std::span<const float> a, std::span<const float> b) = 0;

  /**
   * @brief Hands over the frame for the current settings and the signal
   *        received so far.
   * @return True, with @p frame filled, when that frame differs from the
   *         last one handed over; false, with @p frame untouched,
   *         otherwise.
   */
  virtual bool render(spectrum_frame& frame) = 0;

  /// @brief Waits again for a trigger event in single mode.
  virtual void rearm() = 0;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SPECTRUM_ANALYZER_H
