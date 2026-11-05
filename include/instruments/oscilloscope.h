/**
 * @file oscilloscope.h
 * @brief Interface of the two-channel oscilloscope.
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

#ifndef INSTRUMENTS_OSCILLOSCOPE_H
#define INSTRUMENTS_OSCILLOSCOPE_H

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "instruments/instrument_types.h"

namespace instruments {

/// @brief Horizontal divisions of the oscilloscope's graticule.
inline constexpr std::size_t HORIZONTAL_DIVISIONS = 10;

/// @brief Vertical divisions of the oscilloscope's graticule.
inline constexpr std::size_t VERTICAL_DIVISIONS = 8;

/**
 * @brief How the oscilloscope uses its trigger.
 *
 * - @c off: the trigger is disconnected; frames always show the signal
 *   unsynchronized, whatever events come.
 * - @c automatic: frames are synchronized to trigger events, and when
 *   none comes the oscilloscope keeps showing the signal unsynchronized.
 * - @c normal: a new frame only after a trigger event.
 * - @c single: the first triggered frame stays until rearm().
 */
enum class scope_trigger_mode { off, automatic, normal, single };

/**
 * @brief Everything the user sets on the oscilloscope.
 *
 * The time axis of a frame is measured from its reference instant (see
 * scope_frame).  The screen spans HORIZONTAL_DIVISIONS divisions of
 * @c seconds_per_division; the reference instant sits at the fraction
 * @c trigger_position of its width, displaced by
 * @c horizontal_position.  The left edge of the screen is therefore at
 * @code
 *   horizontal_position
 *     - trigger_position * HORIZONTAL_DIVISIONS * seconds_per_division
 * @endcode
 * seconds, and a negative @c horizontal_position looks further into the
 * past.
 *
 * DESIGN LORE: The vertical scale and position only map amplitudes to
 * the screen, which is the GUI's job: the instrument hands over values
 * in FS whatever they are.  They are part of the settings anyway
 * because autoscale() proposes them.
 */
struct scope_settings {
  /// Points of the horizontal axis (P): the GUI's width in pixels.
  std::size_t width = DEFAULT_WIDTH;
  /// Horizontal scale, common to both channels, in s/div.
  double seconds_per_division = 1e-3;
  /// Horizontal displacement of the screen, in seconds (see above).
  double horizontal_position = 0.0;
  /// Where the reference instant sits on the screen, in [0, 1].
  double trigger_position = 0.5;
  /// Vertical scale of each channel, in FS/div.
  std::array<double, CHANNEL_COUNT> fs_per_division{0.1, 0.1};
  /// Vertical displacement of each channel's trace, in divisions.
  std::array<double, CHANNEL_COUNT> vertical_position{0.0, 0.0};
  /// Channels whose trace the frames carry.
  std::array<bool, CHANNEL_COUNT> visible{true, true};
  /// False keeps the current frame on screen (stopped).
  bool running = true;
  scope_trigger_mode trigger_mode = scope_trigger_mode::automatic;
  trigger_condition trigger;
};

/// @brief One vertex of a trace.
struct trace_vertex {
  double time;  ///< Seconds from the frame's reference instant.
  float value;  ///< Amplitude, in FS.
};

/**
 * @brief What the oscilloscope hands over to be drawn.
 *
 * The reference instant of a triggered frame is its trigger event; in a
 * frame without one (trigger off, or automatic mode with no event) the
 * instrument
 * chooses it.  Each trace is a polyline: its vertices go in
 * non-decreasing time and lie on the screen.
 */
struct scope_frame {
  /// Trace of each channel; empty for a channel that is not visible.
  std::array<std::vector<trace_vertex>, CHANNEL_COUNT> traces;
  /// True when the reference instant is a trigger event.
  bool triggered = false;
};

/**
 * @class oscilloscope
 * @brief Abstract interface of the two-channel oscilloscope.
 *
 * Call order: prepare() once, then configure(), push() and render() in
 * any order and as often as needed.
 *
 * DESIGN LORE: The interface is synchronous and is not thread safe:
 * every method is called from one thread at a time, and none blocks or
 * creates threads.  The application decides which thread runs the
 * instrument; the evaluation harness calls it directly, so its results
 * are reproducible.
 */
class oscilloscope {
 public:
  virtual ~oscilloscope() = default;

  /**
   * @brief Sets the sampling rate of the signals that push() will
   *        deliver, and discards any signal received before.
   * @param sample_rate  Sampling rate F_s, in Hz.
   */
  virtual void prepare(double sample_rate) = 0;

  /// @brief Applies @p settings from now on (takes a copy).
  virtual void configure(const scope_settings& settings) = 0;

  /**
   * @brief Delivers the next samples of both channels.
   *
   * @p a and @p b hold the same number of samples, consecutive with
   * those of the previous call; any number, zero included.  While the
   * oscilloscope is stopped, the samples do not change the frame on
   * screen.
   */
  virtual void push(std::span<const float> a, std::span<const float> b) = 0;

  /**
   * @brief Hands over the frame for the current settings and the signal
   *        received so far.
   * @return True, with @p frame filled, when that frame differs from the
   *         last one handed over; false, with @p frame untouched,
   *         otherwise.
   */
  virtual bool render(scope_frame& frame) = 0;

  /**
   * @brief Proposes settings for the recent signal: the current ones
   *        with new scales and trigger level, as the
   *        statement asks of the autoscale.
   *
   * The proposal is not applied: whoever calls passes it to configure().
   */
  [[nodiscard]] virtual scope_settings autoscale() = 0;

  /// @brief Waits again for a trigger event in single mode.
  virtual void rearm() = 0;
};

}  // namespace instruments

#endif  // INSTRUMENTS_OSCILLOSCOPE_H
