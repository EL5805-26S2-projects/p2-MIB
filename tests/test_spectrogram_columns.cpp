/* Pruebas de las magnitudes por columna del espectrograma: calibración,
 * puntos del eje, resolución y canales visibles.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #39 (FR-16, FR-18, NFR-17, NFR-18): comprobar que cada
 * columna lleva la magnitud calibrada de M2-03 en los puntos de la rejilla
 * de M2-02, con eje lineal y logarítmico.
 */

/**
 * @file test_spectrogram_columns.cpp
 * @brief Tests of the calibrated magnitudes of the spectrogram columns.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <span>
#include <vector>

#include "dsp/analysis_window.h"
#include "dsp/frequency_grid.h"
#include "instruments/factory.h"
#include "instruments/spectrogram.h"

namespace {

using instruments::spectrogram;
using instruments::spectrogram_column;
using instruments::spectrogram_settings;

/// @brief One sinusoid: amplitude * cos(2 pi f n / F_s + phase).
struct tone {
  double amplitude;
  double frequency;
  double phase = 0.3;
};

/// @brief @p count samples of the sum of @p tones at @p fs.
std::vector<float> signal_of(const std::vector<tone>& tones, double fs,
                             std::size_t count) {
  std::vector<float> x(count, 0.0F);
  for (std::size_t n = 0; n < count; ++n) {
    double v = 0.0;
    for (const tone& t : tones) {
      v += t.amplitude * std::cos(2.0 * std::numbers::pi * t.frequency *
                                      static_cast<double>(n) / fs +
                                  t.phase);
    }
    x[n] = static_cast<float>(v);
  }
  return x;
}

/// @brief Pushes @p a and @p b in chunks and returns the last column.
spectrogram_column last_column(spectrogram& dut, std::span<const float> a,
                               std::span<const float> b) {
  constexpr std::size_t kChunk = 1024;
  std::vector<spectrogram_column> batch;
  spectrogram_column last;
  std::size_t offset = 0;
  while (offset < a.size()) {
    const std::size_t frames = std::min(kChunk, a.size() - offset);
    dut.push(a.subspan(offset, frames), b.subspan(offset, frames));
    dut.render(batch);
    if (!batch.empty()) {
      last = std::move(batch.back());
    }
    offset += frames;
  }
  return last;
}

/// @brief Runs @p seconds of the two signals and returns the last column.
spectrogram_column run(spectrogram_settings settings, double fs,
                       const std::vector<tone>& a_tones,
                       const std::vector<tone>& b_tones, double seconds) {
  auto dut = instruments::make_spectrogram();
  dut->prepare(fs);
  dut->configure(settings);
  const auto count = static_cast<std::size_t>(seconds * fs);
  const std::vector<float> a = signal_of(a_tones, fs, count);
  const std::vector<float> b = signal_of(b_tones, fs, count);
  return last_column(*dut, a, b);
}

/// @brief The grid the instrument uses for @p settings at @p fs.
dsp::frequency_grid grid_of(const spectrogram_settings& settings, double fs) {
  dsp::frequency_view view;
  view.width = settings.width;
  view.low_frequency = settings.low_frequency;
  view.high_frequency = settings.high_frequency;
  view.axis = settings.axis;
  return dsp::frequency_grid{view, fs};
}

/// @brief Index of the point of @p points nearest to @p frequency.
std::size_t nearest(std::span<const double> points, double frequency) {
  std::size_t best = 0;
  for (std::size_t k = 1; k < points.size(); ++k) {
    if (std::abs(points[k] - frequency) < std::abs(points[best] - frequency)) {
      best = k;
    }
  }
  return best;
}

/// @brief Loudest magnitude in [@p first, @p last].
std::size_t peak_between(const std::vector<float>& magnitudes,
                         std::size_t first, std::size_t last) {
  std::size_t best = first;
  for (std::size_t k = first; k <= last; ++k) {
    if (magnitudes[k] > magnitudes[best]) {
      best = k;
    }
  }
  return best;
}

/// @brief Peak magnitude and its index in a window around @p center.
struct local_peak {
  std::size_t index;
  float magnitude;
};

local_peak peak_around(const std::vector<float>& magnitudes, std::size_t center,
                       std::size_t radius) {
  const std::size_t first = center > radius ? center - radius : 0;
  const std::size_t last = std::min(center + radius, magnitudes.size() - 1);
  const std::size_t index = peak_between(magnitudes, first, last);
  return {index, magnitudes[index]};
}

/// @brief Amplitude error in dB between @p magnitude and @p amplitude.
double error_db(float magnitude, double amplitude) {
  return 20.0 * std::log10(static_cast<double>(magnitude) / amplitude);
}

spectrogram_settings base_settings() {
  spectrogram_settings settings;
  settings.width = 1000;
  settings.low_frequency = 0.0;
  settings.high_frequency = 24000.0;
  settings.visible = {true, false};
  settings.window_seconds = 0.04;
  settings.overlap = 0.75;
  return settings;
}

}  // namespace

TEST(SpectrogramColumns, CalibrationFrom20HzTo045Fs) {
  constexpr double kFs = 48000.0;
  constexpr double kAmplitude = 0.5;
  const spectrogram_settings settings = base_settings();
  const dsp::frequency_grid grid = grid_of(settings, kFs);
  constexpr double kFrequencies[] = {20.0, 200.0, 2000.0, 12000.0, 21600.0};

  for (const double f : kFrequencies) {
    const spectrogram_column column =
        run(settings, kFs, {{kAmplitude, f}}, {}, 0.5);
    ASSERT_EQ(column.magnitudes[0].size(), grid.size()) << "f = " << f;
    const std::size_t expected = nearest(grid.points(), f);
    const local_peak peak = peak_around(column.magnitudes[0], expected, 0);
    EXPECT_LE(std::abs(error_db(peak.magnitude, kAmplitude)), 1.0)
        << "f = " << f << " Hz, máximo en " << grid.points()[peak.index];
  }
}

TEST(SpectrogramColumns, LinearAndLogAxesUseTheGridPoints) {
  constexpr double kFs = 48000.0;
  constexpr double kAmplitude = 0.25;
  for (const auto axis : {instruments::frequency_axis::linear,
                          instruments::frequency_axis::logarithmic}) {
    spectrogram_settings settings = base_settings();
    settings.width = 400;
    settings.low_frequency = 200.0;
    settings.high_frequency = 4000.0;
    settings.axis = axis;
    settings.window_seconds = 0.08;
    const dsp::frequency_grid grid = grid_of(settings, kFs);
    // P points, uniformly spaced on the axis, with F1 and F2 included.
    ASSERT_EQ(grid.size(), settings.width);
    EXPECT_DOUBLE_EQ(grid.points().front(), settings.low_frequency);
    EXPECT_DOUBLE_EQ(grid.points().back(), settings.high_frequency);
    const std::size_t point = grid.size() / 2;
    const double f = grid.points()[point];

    const spectrogram_column column =
        run(settings, kFs, {{kAmplitude, f}}, {}, 0.5);
    ASSERT_EQ(column.magnitudes[0].size(), grid.size());
    const auto maximum = std::max_element(column.magnitudes[0].begin(),
                                          column.magnitudes[0].end());
    const std::size_t index =
        static_cast<std::size_t>(maximum - column.magnitudes[0].begin());
    EXPECT_EQ(index, point);
    EXPECT_LE(std::abs(error_db(*maximum, kAmplitude)), 1.0)
        << "eje " << static_cast<int>(axis);
  }
}

TEST(SpectrogramColumns, ResolutionWithLinearAndLogAxes) {
  constexpr double kFs = 48000.0;
  constexpr double kAmplitude = 0.4;
  for (const auto axis : {instruments::frequency_axis::linear,
                          instruments::frequency_axis::logarithmic}) {
    spectrogram_settings settings = base_settings();
    settings.width = 600;
    settings.low_frequency = 900.0;
    settings.high_frequency = 1200.0;
    settings.axis = axis;
    settings.window_seconds = 0.05;
    const dsp::frequency_grid grid = grid_of(settings, kFs);

    auto dut = instruments::make_spectrogram();
    dut->prepare(kFs);
    dut->configure(settings);
    const double resolution = dut->resolution_of(settings.window_seconds);
    EXPECT_LE(resolution, 4.0 / settings.window_seconds);
    const double first = 1000.0;
    const double second = first + resolution;

    const spectrogram_column column = run(
        settings, kFs, {{kAmplitude, first}, {kAmplitude, second}}, {}, 0.5);
    const std::vector<float>& magnitudes = column.magnitudes[0];
    ASSERT_EQ(magnitudes.size(), grid.size());

    const std::size_t first_point = nearest(grid.points(), first);
    const std::size_t second_point = nearest(grid.points(), second);
    ASSERT_LT(first_point, second_point);
    const local_peak left = peak_around(magnitudes, first_point, 20);
    const local_peak right = peak_around(magnitudes, second_point, 20);
    ASSERT_LT(left.index, right.index);

    const auto dip_position = std::min_element(
        magnitudes.begin() + static_cast<std::ptrdiff_t>(left.index + 1),
        magnitudes.begin() + static_cast<std::ptrdiff_t>(right.index));
    const float dip = *dip_position;
    EXPECT_LE(20.0 * std::log10(static_cast<double>(dip) /
                                std::min(left.magnitude, right.magnitude)),
              -3.0)
        << "eje " << static_cast<int>(axis);
  }
}

TEST(SpectrogramColumns, BothVisibleChannelsKeepTheirOwnMagnitudes) {
  constexpr double kFs = 48000.0;
  spectrogram_settings settings = base_settings();
  settings.visible = {true, true};
  const spectrogram_column column =
      run(settings, kFs, {{0.5, 1000.0}}, {{0.25, 3000.0}}, 0.5);
  const dsp::frequency_grid grid = grid_of(settings, kFs);
  ASSERT_EQ(column.magnitudes[0].size(), grid.size());
  ASSERT_EQ(column.magnitudes[1].size(), grid.size());

  const local_peak a =
      peak_around(column.magnitudes[0], nearest(grid.points(), 1000.0), 3);
  const local_peak b =
      peak_around(column.magnitudes[1], nearest(grid.points(), 3000.0), 3);
  EXPECT_LE(std::abs(error_db(a.magnitude, 0.5)), 1.0);
  EXPECT_LE(std::abs(error_db(b.magnitude, 0.25)), 1.0);
}

TEST(SpectrogramColumns, HiddenChannelHasNoMagnitudes) {
  constexpr double kFs = 48000.0;
  const spectrogram_settings settings = base_settings();
  const spectrogram_column column =
      run(settings, kFs, {{0.5, 1000.0}}, {{0.25, 3000.0}}, 0.2);
  EXPECT_FALSE(column.magnitudes[0].empty());
  EXPECT_TRUE(column.magnitudes[1].empty());
}

TEST(SpectrogramColumns, ResolutionAndWindowAreInverse) {
  auto dut = instruments::make_spectrogram();
  dut->prepare(48000.0);
  constexpr double kFactor = dsp::analysis_window::RESOLUTION_FACTOR;
  for (const double seconds : {0.005, 0.04, 0.5}) {
    const double resolution = dut->resolution_of(seconds);
    EXPECT_NEAR(resolution, kFactor / seconds, 1e-12);
    EXPECT_LE(resolution, 4.0 / seconds);
    EXPECT_NEAR(dut->window_of(resolution), seconds, 1e-12);
  }
}
