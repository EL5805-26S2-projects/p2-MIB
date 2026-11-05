/**
 * @file test_stream_resampler.cpp
 * @brief Unit tests of the band-limited streaming resampler.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

#include "core/stream_resampler.h"

namespace {

using dsp::stream_resampler;

/// Native frames handed to the resampler per push in these tests.
constexpr std::size_t CHUNK = 1000;
/// Output samples requested per pull, as an audio block would.
constexpr std::size_t BLOCK = 256;

/// Resamples the whole of @p x, pushing @p chunk frames at a time.
std::vector<float> resample(const std::vector<float>& x, std::size_t in_rate,
                            std::size_t out_rate, std::size_t chunk = CHUNK,
                            std::size_t block = BLOCK) {
  stream_resampler r;
  r.configure(in_rate, out_rate, chunk);
  std::vector<float> y;
  std::vector<float> out(block);
  std::size_t next = 0;
  while (!r.exhausted()) {
    const std::size_t n = r.pull(out);
    y.insert(y.end(), out.begin(), out.begin() + static_cast<long>(n));
    if (n == block) {
      continue;
    }
    if (next < x.size()) {
      const std::size_t count =
          std::min({chunk, r.free_input(), x.size() - next});
      next += r.push(std::span<const float>(x.data() + next, count));
    } else {
      r.finish();
    }
  }
  return y;
}

std::vector<float> sine(double freq, std::size_t rate, std::size_t length) {
  std::vector<float> x(length);
  for (std::size_t n = 0; n < length; ++n) {
    x[n] = static_cast<float>(
        0.5 * std::sin(2.0 * std::numbers::pi * freq * static_cast<double>(n) /
                       static_cast<double>(rate)));
  }
  return x;
}

/// Largest deviation from the ideal sine, away from the stream edges
/// where the kernel sees the zeros before and after the signal.
double max_sine_error(const std::vector<float>& y, double freq,
                      std::size_t rate) {
  double worst = 0.0;
  for (std::size_t n = stream_resampler::TAPS;
       n + stream_resampler::TAPS < y.size(); ++n) {
    const double ideal =
        0.5 * std::sin(2.0 * std::numbers::pi * freq * static_cast<double>(n) /
                       static_cast<double>(rate));
    worst = std::max(worst, std::abs(static_cast<double>(y[n]) - ideal));
  }
  return worst;
}

TEST(StreamResamplerTest, EqualRatesAreBitExact) {
  const std::vector<float> x = sine(997.0, 48000, 10007);
  EXPECT_EQ(resample(x, 48000, 48000), x);
}

TEST(StreamResamplerTest, UpsampledLengthIsExact) {
  // ceil(44100 * 48000 / 44100) = 48000: one second stays one second.
  EXPECT_EQ(resample(sine(440.0, 44100, 44100), 44100, 48000).size(), 48000u);
}

TEST(StreamResamplerTest, DownsampledLengthIsExact) {
  EXPECT_EQ(resample(sine(440.0, 48000, 48000), 48000, 44100).size(), 44100u);
}

TEST(StreamResamplerTest, ShortStreamLengthRoundsUp) {
  // Boundary: 1000 frames at 44.1 kHz last 1088.4 output samples at 48 kHz.
  EXPECT_EQ(resample(sine(440.0, 44100, 1000), 44100, 48000).size(), 1089u);
}

TEST(StreamResamplerTest, UpsamplingPreservesASineWithoutDrift) {
  // Five seconds: a rate error of 0.3 % would shift the last second by
  // whole cycles, so the error bound also proves there is no drift.
  const auto y = resample(sine(1000.0, 44100, 5 * 44100), 44100, 48000);
  EXPECT_LT(max_sine_error(y, 1000.0, 48000), 1.0e-3);
}

TEST(StreamResamplerTest, DownsamplingPreservesASineWithoutDrift) {
  const auto y = resample(sine(5000.0, 48000, 5 * 48000), 48000, 44100);
  EXPECT_LT(max_sine_error(y, 5000.0, 44100), 1.0e-3);
}

TEST(StreamResamplerTest, DownsamplingRejectsWhatWouldAlias) {
  // 23.5 kHz exists at 48 kHz but not at 44.1 kHz (Nyquist 22.05 kHz):
  // without an anti-aliasing filter it would fold down to 20.6 kHz.
  const auto y = resample(sine(23500.0, 48000, 48000), 48000, 44100);
  double energy = 0.0;
  for (std::size_t n = stream_resampler::TAPS;
       n + stream_resampler::TAPS < y.size(); ++n) {
    energy += static_cast<double>(y[n]) * static_cast<double>(y[n]);
  }
  const double rms = std::sqrt(
      energy / static_cast<double>(y.size() - 2 * stream_resampler::TAPS));
  EXPECT_LT(rms, 0.01);  // the input RMS is 0.35
}

TEST(StreamResamplerTest, ChunkingDoesNotChangeTheOutput) {
  const std::vector<float> x = sine(1234.0, 44100, 20000);
  EXPECT_EQ(resample(x, 44100, 48000, 1, 7), resample(x, 44100, 48000));
}

TEST(StreamResamplerTest, ExhaustedOnlyAfterFinishAndDraining) {
  stream_resampler r;
  r.configure(44100, 48000, CHUNK);
  const std::vector<float> x(100, 0.5f);
  (void)r.push(x);
  std::vector<float> out(BLOCK);
  (void)r.pull(out);
  EXPECT_FALSE(r.exhausted());
  r.finish();
  EXPECT_FALSE(r.exhausted());  // outputs are still pending
  while (r.pull(out) > 0) {
  }
  EXPECT_TRUE(r.exhausted());
}

TEST(StreamResamplerTest, PushTakesNoMoreThanFits) {
  stream_resampler r;
  r.configure(44100, 48000, CHUNK);
  const std::vector<float> x(10 * CHUNK, 0.5f);
  const std::size_t room = r.free_input();
  EXPECT_EQ(r.push(x), room);
  EXPECT_EQ(r.free_input(), 0u);
}

}  // namespace
