/**
 * @file test_instruments.cpp
 * @brief Tests of the instrument factory and the provisional
 *        instruments.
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

#include <gtest/gtest.h>

#include <vector>

#include "instruments/factory.h"
#include "instruments/provisional_instruments.h"

namespace {

using instruments::channel;
using instruments::scope_frame;
using instruments::scope_settings;
using instruments::spectrogram_column;
using instruments::spectrogram_settings;
using instruments::spectrum_frame;
using instruments::spectrum_settings;

constexpr double SAMPLE_RATE = 48000.0;
constexpr std::size_t BLOCK = 256;

}  // namespace

TEST(InstrumentTypesTest, ChannelsIndexArraysInOrder) {
  EXPECT_EQ(instruments::index(channel::a), 0u);
  EXPECT_EQ(instruments::index(channel::b), 1u);
  EXPECT_LT(instruments::index(channel::b), instruments::CHANNEL_COUNT);
}

TEST(InstrumentFactoryTest, CreatesBothInstruments) {
  EXPECT_NE(instruments::make_oscilloscope(), nullptr);
  EXPECT_NE(instruments::make_spectrum_analyzer(), nullptr);
  EXPECT_NE(instruments::make_spectrogram(), nullptr);
}

TEST(ProvisionalOscilloscopeTest, HandsOverOneEmptyFramePerConfiguration) {
  instruments::provisional_oscilloscope scope;
  scope.prepare(SAMPLE_RATE);
  scope.configure(scope_settings{});

  scope_frame frame;
  frame.triggered = true;
  ASSERT_TRUE(scope.render(frame));
  EXPECT_TRUE(frame.traces[0].empty());
  EXPECT_TRUE(frame.traces[1].empty());
  EXPECT_FALSE(frame.triggered);

  const std::vector<float> samples(BLOCK, 0.5f);
  scope.push(samples, samples);
  EXPECT_FALSE(scope.render(frame));

  scope.configure(scope_settings{});
  EXPECT_TRUE(scope.render(frame));
}

TEST(ProvisionalOscilloscopeTest, AutoscaleProposesTheCurrentSettings) {
  instruments::provisional_oscilloscope scope;
  scope.prepare(SAMPLE_RATE);
  scope_settings settings;
  settings.seconds_per_division = 2e-3;
  settings.fs_per_division[1] = 0.5;
  scope.configure(settings);

  const scope_settings proposal = scope.autoscale();
  EXPECT_EQ(proposal.seconds_per_division, settings.seconds_per_division);
  EXPECT_EQ(proposal.fs_per_division, settings.fs_per_division);
}

TEST(ProvisionalSpectrumAnalyzerTest, HandsOverOneEmptyFramePerConfiguration) {
  instruments::provisional_spectrum_analyzer analyzer;
  analyzer.prepare(SAMPLE_RATE);
  analyzer.configure(spectrum_settings{});

  spectrum_frame frame;
  frame.phase_valid = true;
  ASSERT_TRUE(analyzer.render(frame));
  EXPECT_TRUE(frame.points.empty());
  EXPECT_FALSE(frame.phase_valid);

  const std::vector<float> samples(BLOCK, 0.5f);
  analyzer.push(samples, samples);
  EXPECT_FALSE(analyzer.render(frame));

  analyzer.configure(spectrum_settings{});
  EXPECT_TRUE(analyzer.render(frame));
}

TEST(ProvisionalSpectrogramTest, HandsOverNoColumns) {
  instruments::provisional_spectrogram spectrogram;
  spectrogram.prepare(SAMPLE_RATE);
  spectrogram.configure(spectrogram_settings{});
  const std::vector<float> samples(BLOCK, 0.5f);
  spectrogram.push(samples, samples);
  std::vector<spectrogram_column> columns(3);
  EXPECT_EQ(spectrogram.render(columns), 0u);
  EXPECT_TRUE(columns.empty());
}

TEST(ProvisionalSpectrogramTest, ConvertsBetweenWindowAndResolution) {
  const instruments::provisional_spectrogram spectrogram;
  const double window = 0.04;
  EXPECT_NEAR(spectrogram.window_of(spectrogram.resolution_of(window)), window,
              1e-12);
}
