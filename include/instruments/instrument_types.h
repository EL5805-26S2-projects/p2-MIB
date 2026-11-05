/**
 * @file instrument_types.h
 * @brief Types shared by both instruments: channels and trigger events.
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

#ifndef INSTRUMENTS_INSTRUMENT_TYPES_H
#define INSTRUMENTS_INSTRUMENT_TYPES_H

#include <cstddef>
#include <cstdint>

/**
 * @namespace instruments
 * @brief The two measurement instruments of Project 2: the oscilloscope
 *        and the spectrum analyzer.
 *
 * DESIGN LORE: The interfaces of this namespace describe the finished
 * instruments only: what the user sets (scales, view, trigger) and what
 * the instrument hands over to be drawn (traces in physical
 * coordinates).  They say nothing about how a frame is computed, so
 * every group designs that part.  The professor's evaluation harness
 * uses the instruments only through these interfaces.
 */
namespace instruments {

/// @brief Number of channels both instruments observe.
inline constexpr std::size_t CHANNEL_COUNT = 2;

/// @brief Number of points of the horizontal axis that a settings
///        object asks for when nobody chooses (the value of P).
inline constexpr std::size_t DEFAULT_WIDTH = 1000;

/**
 * @brief The channels both instruments observe.
 *
 * Channel A is the signal of the source before the processing path,
 * and channel B the signal at its output.
 */
enum class channel : std::uint8_t { a = 0, b = 1 };

/// @brief Position of @p c in arrays indexed by channel.
constexpr std::size_t index(channel c) {
  return static_cast<std::size_t>(c);
}

/// @brief Direction in which the signal crosses the trigger level.
enum class slope : std::uint8_t { rising, falling };

/**
 * @brief The event a trigger waits for: the signal of @c source crosses
 *        @c level in the direction @c edge.
 */
struct trigger_condition {
  channel source = channel::a;  ///< Channel whose signal is watched.
  float level = 0.0f;           ///< Level to cross, in FS.
  slope edge = slope::rising;   ///< Direction of the crossing.
};

}  // namespace instruments

#endif  // INSTRUMENTS_INSTRUMENT_TYPES_H
