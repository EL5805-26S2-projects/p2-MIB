/**
 * @file provisional_instruments.cpp
 * @brief Provisional instruments that hand over empty frames.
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

#include "instruments/provisional_instruments.h"

namespace instruments {

// ---------------------------------------------------------------------------
// provisional_oscilloscope
// ---------------------------------------------------------------------------

void provisional_oscilloscope::prepare(double /*sample_rate*/) {
  frame_pending_ = true;
}

void provisional_oscilloscope::configure(const scope_settings& settings) {
  settings_ = settings;
  frame_pending_ = true;
}

void provisional_oscilloscope::push(std::span<const float> /*a*/,
                                    std::span<const float> /*b*/) {}

bool provisional_oscilloscope::render(scope_frame& frame) {
  if (!frame_pending_) {
    return false;
  }
  frame = scope_frame{};
  frame_pending_ = false;
  return true;
}

scope_settings provisional_oscilloscope::autoscale() {
  return settings_;
}

void provisional_oscilloscope::rearm() {}

// ---------------------------------------------------------------------------
// provisional_spectrum_analyzer
// ---------------------------------------------------------------------------

void provisional_spectrum_analyzer::prepare(double /*sample_rate*/) {
  frame_pending_ = true;
}

void provisional_spectrum_analyzer::configure(
    const spectrum_settings& /*settings*/) {
  frame_pending_ = true;
}

void provisional_spectrum_analyzer::push(std::span<const float> /*a*/,
                                         std::span<const float> /*b*/) {}

bool provisional_spectrum_analyzer::render(spectrum_frame& frame) {
  if (!frame_pending_) {
    return false;
  }
  frame = spectrum_frame{};
  frame_pending_ = false;
  return true;
}

void provisional_spectrum_analyzer::rearm() {}

// ---------------------------------------------------------------------------
// provisional_spectrogram
// ---------------------------------------------------------------------------

void provisional_spectrogram::prepare(double /*sample_rate*/) {}

void provisional_spectrogram::configure(
    const spectrogram_settings& /*settings*/) {}

void provisional_spectrogram::push(std::span<const float> /*a*/,
                                   std::span<const float> /*b*/) {}

std::size_t provisional_spectrogram::render(
    std::vector<spectrogram_column>& columns) {
  columns.clear();
  return 0;
}

double provisional_spectrogram::resolution_of(double window_seconds) const {
  return 1.0 / window_seconds;
}

double provisional_spectrogram::window_of(double resolution_hz) const {
  return 1.0 / resolution_hz;
}

}  // namespace instruments
