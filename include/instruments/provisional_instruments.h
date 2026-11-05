/**
 * @file provisional_instruments.h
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

#ifndef INSTRUMENTS_PROVISIONAL_INSTRUMENTS_H
#define INSTRUMENTS_PROVISIONAL_INSTRUMENTS_H

#include <span>

#include "instruments/oscilloscope.h"
#include "instruments/spectrogram.h"
#include "instruments/spectrum_analyzer.h"

namespace instruments {

/**
 * @class provisional_oscilloscope
 * @brief Placeholder that keeps its settings and hands over empty
 *        frames, so the program compiles and runs before the group's
 *        oscilloscope exists.
 */
class provisional_oscilloscope final : public oscilloscope {
 public:
  void prepare(double sample_rate) override;
  void configure(const scope_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  /// @brief An empty frame after prepare() or configure(); then false.
  bool render(scope_frame& frame) override;
  /// @brief The current settings, unchanged.
  [[nodiscard]] scope_settings autoscale() override;
  void rearm() override;

 private:
  scope_settings settings_;
  bool frame_pending_ = true;
};

/**
 * @class provisional_spectrum_analyzer
 * @brief Placeholder that hands over empty frames, so the program
 *        compiles and runs before the group's analyzer exists.
 */
class provisional_spectrum_analyzer final : public spectrum_analyzer {
 public:
  void prepare(double sample_rate) override;
  void configure(const spectrum_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  /// @brief An empty frame after prepare() or configure(); then false.
  bool render(spectrum_frame& frame) override;
  void rearm() override;

 private:
  bool frame_pending_ = true;
};

/**
 * @class provisional_spectrogram
 * @brief Placeholder that hands over no columns, so the program compiles
 *        and runs before the group's spectrogram exists.
 */
class provisional_spectrogram final : public spectrogram {
 public:
  void prepare(double sample_rate) override;
  void configure(const spectrogram_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  /// @brief Always no column.
  std::size_t render(std::vector<spectrogram_column>& columns) override;
  /// @brief 1 / T_w, only so the GUI has something to show.
  [[nodiscard]] double resolution_of(double window_seconds) const override;
  [[nodiscard]] double window_of(double resolution_hz) const override;
};

}  // namespace instruments

#endif  // INSTRUMENTS_PROVISIONAL_INSTRUMENTS_H
