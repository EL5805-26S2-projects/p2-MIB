/* Pruebas de la reducción del espectrograma a la imagen de la pantalla:
 * máximo por píxel de tiempo, canales independientes, desplazamiento y
 * reinicio al cambiar la vista.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-21): comprobar que un pico de una sola
 * ventana sobrevive a la reducción, que A y B no se mezclan, y que la
 * ventana visible se desplaza con las columnas nuevas.
 */

/**
 * @file test_spectrogram_reducer.cpp
 * @brief Tests of the maximum-per-time-pixel reduction.
 */

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "app/spectrogram_link.h"
#include "app/spectrogram_reducer.h"
#include "instruments/instrument_types.h"
#include "instruments/spectrogram.h"

namespace {

using app::spectrogram_display;
using app::spectrogram_frame;
using app::spectrogram_reducer;
using instruments::spectrogram_column;

constexpr std::size_t POINTS = 3;

/// @brief A column at @p time with the given magnitudes in A and B.
spectrogram_column make_column(double time, const std::vector<float>& a,
                               const std::vector<float>& b) {
  spectrogram_column column;
  column.time = time;
  column.magnitudes[static_cast<std::size_t>(instruments::channel::a)] = a;
  column.magnitudes[static_cast<std::size_t>(instruments::channel::b)] = b;
  return column;
}

/// @brief Reducer that keeps both channels with @p display.
spectrogram_reducer make_reducer(const spectrogram_display& display) {
  spectrogram_reducer reducer;
  reducer.configure(display);
  reducer.set_visible({true, true});
  return reducer;
}

/// @brief Magnitude of @p c at time pixel @p pixel and point @p point.
float at(const spectrogram_frame& frame, instruments::channel c,
         std::size_t pixel, std::size_t point) {
  return frame.magnitudes[static_cast<std::size_t>(c)]
                         [pixel * frame.frequency_points + point];
}

}  // namespace

TEST(SpectrogramReducerTest, ClampsDisplayToTheAllowedRange) {
  spectrogram_reducer reducer;
  reducer.configure(spectrogram_display{0.2, 0});
  EXPECT_DOUBLE_EQ(reducer.display().visible_seconds, app::MIN_VISIBLE_SECONDS);
  EXPECT_EQ(reducer.display().time_bins, 1u);

  reducer.configure(spectrogram_display{120.0, 700});
  EXPECT_DOUBLE_EQ(reducer.display().visible_seconds, app::MAX_VISIBLE_SECONDS);
  EXPECT_EQ(reducer.display().time_bins, 700u);
}

TEST(SpectrogramReducerTest, KeepsThePeakOfASingleWindow) {
  // Four time pixels of one second each: many columns share one pixel.
  spectrogram_reducer reducer = make_reducer(spectrogram_display{4.0, 4});
  const std::vector<float> quiet(POINTS, 0.0f);
  for (int i = 0; i < 50; ++i) {
    std::vector<float> a = quiet;
    if (i == 17) {
      a[2] = 0.8f;  // One column only, as a sinusoid during one window.
    }
    const spectrogram_column column = make_column(0.01 * i, a, quiet);
    reducer.append(std::span<const spectrogram_column>(&column, 1));
  }

  spectrogram_frame frame;
  reducer.build(frame);
  ASSERT_EQ(frame.time_bins, 4u);
  ASSERT_EQ(frame.frequency_points, POINTS);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::a, 0, 2), 0.8f);
  EXPECT_FLOAT_EQ(frame.peak[0], 0.8f);
}

TEST(SpectrogramReducerTest, CombinesColumnsWithAnElementWiseMaximum) {
  spectrogram_reducer reducer = make_reducer(spectrogram_display{4.0, 4});
  const spectrogram_column first =
      make_column(0.1, {0.5f, 0.1f, 0.0f}, {0.0f, 0.0f, 0.0f});
  const spectrogram_column second =
      make_column(0.2, {0.2f, 0.8f, 0.0f}, {0.0f, 0.0f, 0.0f});
  const std::array<spectrogram_column, 2> columns{first, second};
  reducer.append(columns);

  spectrogram_frame frame;
  reducer.build(frame);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::a, 0, 0), 0.5f);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::a, 0, 1), 0.8f);
}

TEST(SpectrogramReducerTest, KeepsChannelsIndependent) {
  spectrogram_reducer reducer = make_reducer(spectrogram_display{4.0, 4});
  const spectrogram_column column =
      make_column(0.1, {0.9f, 0.0f, 0.0f}, {0.0f, 0.4f, 0.0f});
  reducer.append(std::span<const spectrogram_column>(&column, 1));

  spectrogram_frame frame;
  reducer.build(frame);
  ASSERT_EQ(frame.magnitudes[0].size(), 4u * POINTS);
  ASSERT_EQ(frame.magnitudes[1].size(), 4u * POINTS);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::a, 0, 0), 0.9f);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::b, 0, 1), 0.4f);
  EXPECT_FLOAT_EQ(frame.peak[0], 0.9f);
  EXPECT_FLOAT_EQ(frame.peak[1], 0.4f);
}

TEST(SpectrogramReducerTest, HiddenChannelHasNoImage) {
  spectrogram_reducer reducer;
  reducer.configure(spectrogram_display{4.0, 4});
  reducer.set_visible({true, false});
  const spectrogram_column column =
      make_column(0.1, {0.9f, 0.0f, 0.0f}, {0.0f, 0.4f, 0.0f});
  reducer.append(std::span<const spectrogram_column>(&column, 1));

  spectrogram_frame frame;
  reducer.build(frame);
  EXPECT_EQ(frame.magnitudes[0].size(), 4u * POINTS);
  EXPECT_TRUE(frame.magnitudes[1].empty());
}

TEST(SpectrogramReducerTest, WindowStartsAtZeroAndThenScrolls) {
  spectrogram_reducer reducer = make_reducer(spectrogram_display{4.0, 4});
  const spectrogram_column first = make_column(
      0.5, std::vector<float>(POINTS, 0.1f), std::vector<float>(POINTS, 0.0f));
  reducer.append(std::span<const spectrogram_column>(&first, 1));

  spectrogram_frame frame;
  reducer.build(frame);
  EXPECT_DOUBLE_EQ(frame.start_time, 0.0);
  EXPECT_DOUBLE_EQ(frame.end_time, 4.0);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::a, 0, 0), 0.1f);

  // After the fourth bin, the window holds the newest four bins.
  const spectrogram_column fourth = make_column(
      4.5, std::vector<float>(POINTS, 0.2f), std::vector<float>(POINTS, 0.0f));
  reducer.append(std::span<const spectrogram_column>(&fourth, 1));
  reducer.build(frame);
  EXPECT_DOUBLE_EQ(frame.start_time, 1.0);
  EXPECT_DOUBLE_EQ(frame.end_time, 5.0);
  EXPECT_FLOAT_EQ(at(frame, instruments::channel::a, 3, 0), 0.2f);

  const spectrogram_column fifth = make_column(
      5.5, std::vector<float>(POINTS, 0.3f), std::vector<float>(POINTS, 0.0f));
  reducer.append(std::span<const spectrogram_column>(&fifth, 1));
  reducer.build(frame);
  EXPECT_DOUBLE_EQ(frame.start_time, 2.0);
  EXPECT_DOUBLE_EQ(frame.end_time, 6.0);
}

TEST(SpectrogramReducerTest, NewDisplayForgetsTheOldBins) {
  spectrogram_reducer reducer = make_reducer(spectrogram_display{4.0, 4});
  const spectrogram_column column = make_column(
      0.5, std::vector<float>(POINTS, 0.5f), std::vector<float>(POINTS, 0.5f));
  reducer.append(std::span<const spectrogram_column>(&column, 1));
  ASSERT_FALSE(reducer.empty());

  reducer.configure(spectrogram_display{8.0, 8});
  EXPECT_TRUE(reducer.empty());

  spectrogram_frame frame;
  reducer.build(frame);
  EXPECT_EQ(frame.time_bins, 8u);
  EXPECT_DOUBLE_EQ(frame.bin_seconds, 1.0);
  EXPECT_TRUE(frame.magnitudes[0].empty());
}

TEST(SpectrogramReducerTest, NewVisibilityForgetsTheOldBins) {
  spectrogram_reducer reducer = make_reducer(spectrogram_display{4.0, 4});
  const spectrogram_column column = make_column(
      0.5, std::vector<float>(POINTS, 0.5f), std::vector<float>(POINTS, 0.5f));
  reducer.append(std::span<const spectrogram_column>(&column, 1));
  ASSERT_FALSE(reducer.empty());

  reducer.set_visible({false, true});
  EXPECT_TRUE(reducer.empty());
}
