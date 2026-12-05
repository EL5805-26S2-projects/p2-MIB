/* Pruebas del segmentador de ventanas y de la cadencia temporal del
 * espectrograma a través de su interfaz.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: el grupo (EL5805)
 * Razón guía: #38 (FR-17, NFR-19, NFR-20): verificar una columna por
 * avance H, sus instantes, la continuidad al reconfigurar y la ventana que
 * contiene una aparición.
 */

/**
 * @file test_spectrogram_segmenter.cpp
 * @brief Tests of dsp::spectrogram_segmenter and of the column cadence.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <vector>

#include "dsp/analysis_window.h"
#include "dsp/spectrogram_segmenter.h"
#include "instruments/factory.h"
#include "instruments/spectrogram.h"

namespace {

using dsp::spectrogram_segmenter;

/// @brief N and H, in samples, that the instrument uses for T_w, o, F_s.
struct timing {
  std::size_t length;
  double hop;
};

timing timing_of(double window_seconds, double overlap, double sample_rate) {
  const double raw =
      std::max(static_cast<double>(dsp::analysis_window::MIN_LENGTH),
               std::round(window_seconds * sample_rate));
  const double hop = std::max(1.0, (1.0 - overlap) * raw);
  return {static_cast<std::size_t>(raw), hop};
}

/// @brief Windows of @p available samples with the given timing.
std::vector<spectrogram_segmenter::window> windows_of(double sample_rate,
                                                      timing t,
                                                      std::int64_t available) {
  spectrogram_segmenter segmenter;
  segmenter.prepare(sample_rate);
  segmenter.configure(t.length, t.hop);
  std::vector<spectrogram_segmenter::window> windows;
  segmenter.consume(available, windows);
  return windows;
}

/// @brief First sample at which the window @p index starts.
std::int64_t start_of(std::size_t index, timing t) {
  return static_cast<std::int64_t>(
      std::llround(static_cast<double>(index) * t.hop));
}

/// @brief Centre of the window @p index, in seconds.
double center_of(std::size_t index, timing t, double sample_rate) {
  return (static_cast<double>(start_of(index, t)) +
          static_cast<double>(t.length - 1) * 0.5) /
         sample_rate;
}

}  // namespace

TEST(SpectrogramSegmenter, OneColumnPerHopAtSeveralSampleRates) {
  constexpr double kRates[] = {8000.0, 44100.0, 48000.0, 96000.0};
  constexpr double kWindowSeconds = 0.04;
  constexpr double kOverlap = 0.75;
  for (const double fs : kRates) {
    const timing t = timing_of(kWindowSeconds, kOverlap, fs);
    const auto available = static_cast<std::int64_t>(fs);  // 1 s
    const auto windows = windows_of(fs, t, available);

    std::size_t expected = 0;
    while (start_of(expected, t) + static_cast<std::int64_t>(t.length) <=
           available) {
      ++expected;
    }
    ASSERT_EQ(windows.size(), expected) << "F_s = " << fs;
    for (std::size_t k = 0; k < windows.size(); ++k) {
      EXPECT_EQ(windows[k].first, start_of(k, t)) << "F_s = " << fs;
      EXPECT_NEAR(windows[k].center, center_of(k, t, fs), 1e-12)
          << "F_s = " << fs << ", columna " << k;
    }
    // Instants spaced H with at most one sample of error.
    const double hop_seconds = t.hop / fs;
    const double one_sample = 1.0 / fs;
    for (std::size_t k = 1; k < windows.size(); ++k) {
      EXPECT_LE(
          std::abs((windows[k].center - windows[k - 1].center) - hop_seconds),
          one_sample)
          << "F_s = " << fs << ", columna " << k;
    }
  }
}

TEST(SpectrogramSegmenter, FractionalHopKeepsItsFraction) {
  constexpr double kFs = 44100.0;
  const timing t = timing_of(0.04, 0.9, kFs);
  ASSERT_NE(t.hop, std::floor(t.hop));
  const auto available = static_cast<std::int64_t>(0.5 * kFs);
  const auto windows = windows_of(kFs, t, available);
  ASSERT_GT(windows.size(), 10U);

  const double one_sample = 1.0 / kFs;
  for (std::size_t k = 1; k < windows.size(); ++k) {
    EXPECT_LE(
        std::abs((windows[k].center - windows[k - 1].center) - t.hop / kFs),
        one_sample)
        << "columna " << k;
  }
  // Starting the k-th window at round(k H) bounds the accumulated error.
  for (std::size_t k = 0; k < windows.size(); ++k) {
    EXPECT_LE(std::abs(static_cast<double>(windows[k].first) -
                       static_cast<double>(k) * t.hop),
              1.0);
  }
}

TEST(SpectrogramSegmenter, ReconfigureContinuesWithoutGapOrRepeat) {
  constexpr double kFs = 48000.0;
  const timing old_timing = timing_of(0.04, 0.75, kFs);
  const timing new_timing = timing_of(0.02, 0.75, kFs);
  ASSERT_NE(old_timing.hop, new_timing.hop);

  spectrogram_segmenter segmenter;
  segmenter.prepare(kFs);
  segmenter.configure(old_timing.length, old_timing.hop);
  std::vector<spectrogram_segmenter::window> windows;
  segmenter.consume(24000, windows);
  const std::size_t old_count = windows.size();
  ASSERT_GT(old_count, 0U);

  segmenter.configure(new_timing.length, new_timing.hop);
  segmenter.consume(48000, windows);
  ASSERT_GT(windows.size(), old_count);

  const double new_hop_seconds = new_timing.hop / kFs;
  const double one_sample = 1.0 / kFs;
  for (std::size_t k = old_count; k < windows.size(); ++k) {
    EXPECT_GT(windows[k].center, windows[k - 1].center) << "columna " << k;
    EXPECT_LE(
        std::abs((windows[k].center - windows[k - 1].center) - new_hop_seconds),
        one_sample)
        << "columna " << k;
  }
}

TEST(SpectrogramSegmenter, ChangingOnlyTheWindowKeepsTheHopSchedule) {
  constexpr double kFs = 48000.0;
  const timing old_timing = timing_of(0.04, 0.75, kFs);
  // T_w = 20 ms with o = 50 % gives the same hop as 40 ms with o = 75 %.
  const timing new_timing = timing_of(0.02, 0.5, kFs);
  ASSERT_EQ(old_timing.hop, new_timing.hop);
  ASSERT_NE(old_timing.length, new_timing.length);

  spectrogram_segmenter segmenter;
  segmenter.prepare(kFs);
  segmenter.configure(old_timing.length, old_timing.hop);
  std::vector<spectrogram_segmenter::window> windows;
  segmenter.consume(24000, windows);
  const std::size_t old_count = windows.size();
  ASSERT_GT(old_count, 0U);

  segmenter.configure(new_timing.length, new_timing.hop);
  segmenter.consume(24000, windows);
  ASSERT_GT(windows.size(), old_count);
  EXPECT_NEAR(windows[old_count].center - windows[old_count - 1].center,
              old_timing.hop / kFs, 1.0 / kFs);
}

TEST(SpectrogramSegmenter, FirstWindowThatContainsAnOnsetIsWithinTheBound) {
  constexpr double kFs = 48000.0;
  constexpr double kWindowSeconds = 0.04;
  constexpr double kOverlap = 0.75;
  constexpr double kOnset = 0.203;
  const timing t = timing_of(kWindowSeconds, kOverlap, kFs);
  const auto windows = windows_of(kFs, t, static_cast<std::int64_t>(kFs));

  const auto onset_sample = static_cast<std::int64_t>(std::ceil(kOnset * kFs));
  const auto first = std::ranges::find_if(
      windows,
      [onset_sample](const auto& w) { return w.first >= onset_sample; });
  ASSERT_NE(first, windows.end());
  const double bound = kOnset + kWindowSeconds / 2.0 + t.hop / kFs;
  EXPECT_GE(first->center, kOnset);
  EXPECT_LE(first->center, bound);
}

TEST(SpectrogramWindows, InterfaceProducesOneColumnPerHop) {
  constexpr double kFs = 48000.0;
  constexpr std::size_t kChunk = 1000;
  auto instrument = instruments::make_spectrogram();
  instrument->prepare(kFs);
  instruments::spectrogram_settings settings;
  settings.window_seconds = 0.04;
  settings.overlap = 0.75;
  instrument->configure(settings);

  const timing t = timing_of(settings.window_seconds, settings.overlap, kFs);
  std::vector<float> a(kChunk, 0.25F);
  std::vector<float> b(kChunk, 0.125F);
  std::vector<instruments::spectrogram_column> all;
  std::vector<instruments::spectrogram_column> batch;
  for (std::size_t pushed = 0; pushed < static_cast<std::size_t>(kFs);
       pushed += kChunk) {
    instrument->push(a, b);
    instrument->render(batch);
    all.insert(all.end(), std::make_move_iterator(batch.begin()),
               std::make_move_iterator(batch.end()));
  }

  std::size_t expected = 0;
  while (start_of(expected, t) + static_cast<std::int64_t>(t.length) <=
         static_cast<std::int64_t>(kFs)) {
    ++expected;
  }
  ASSERT_EQ(all.size(), expected);
  for (std::size_t k = 0; k < all.size(); ++k) {
    EXPECT_NEAR(all[k].time, center_of(k, t, kFs), 1e-12) << "columna " << k;
  }

  // render() with no new signal hands over no column and empties the vector.
  EXPECT_EQ(instrument->render(batch), 0U);
  EXPECT_TRUE(batch.empty());
}

TEST(SpectrogramWindows, InterfaceContinuesAfterChangingWindowAndOverlap) {
  constexpr double kFs = 48000.0;
  constexpr std::size_t kChunk = 1000;
  auto instrument = instruments::make_spectrogram();
  instrument->prepare(kFs);
  instruments::spectrogram_settings settings;
  settings.window_seconds = 0.04;
  settings.overlap = 0.75;
  instrument->configure(settings);

  std::vector<float> a(kChunk, 0.25F);
  std::vector<float> b(kChunk, 0.125F);
  std::vector<instruments::spectrogram_column> all;
  std::vector<instruments::spectrogram_column> batch;
  for (std::size_t pushed = 0; pushed < 24000; pushed += kChunk) {
    instrument->push(a, b);
    instrument->render(batch);
    all.insert(all.end(), std::make_move_iterator(batch.begin()),
               std::make_move_iterator(batch.end()));
  }
  const std::size_t old_count = all.size();
  ASSERT_GT(old_count, 0U);

  settings.window_seconds = 0.02;
  settings.overlap = 0.75;
  instrument->configure(settings);
  for (std::size_t pushed = 24000; pushed < static_cast<std::size_t>(kFs);
       pushed += kChunk) {
    instrument->push(a, b);
    instrument->render(batch);
    all.insert(all.end(), std::make_move_iterator(batch.begin()),
               std::make_move_iterator(batch.end()));
  }
  ASSERT_GT(all.size(), old_count);

  const timing t = timing_of(settings.window_seconds, settings.overlap, kFs);
  const double new_hop_seconds = t.hop / kFs;
  const double one_sample = 1.0 / kFs;
  for (std::size_t k = old_count; k < all.size(); ++k) {
    EXPECT_GT(all[k].time, all[k - 1].time) << "columna " << k;
    EXPECT_LE(std::abs((all[k].time - all[k - 1].time) - new_hop_seconds),
              one_sample)
        << "columna " << k;
  }
}

TEST(SpectrogramWindows, PrepareDiscardsTheSignalReceivedBefore) {
  constexpr double kFs = 48000.0;
  auto instrument = instruments::make_spectrogram();
  instrument->prepare(kFs);
  instruments::spectrogram_settings settings;
  settings.window_seconds = 0.04;
  settings.overlap = 0.75;
  instrument->configure(settings);

  std::vector<float> signal(48000, 0.25F);
  instrument->push(signal, signal);
  std::vector<instruments::spectrogram_column> columns;
  instrument->render(columns);
  ASSERT_GT(columns.size(), 0U);
  const double first_time = columns.front().time;

  instrument->prepare(kFs);
  std::vector<float> short_signal(4800, 0.25F);
  instrument->push(short_signal, short_signal);
  instrument->render(columns);
  const timing t = timing_of(settings.window_seconds, settings.overlap, kFs);
  ASSERT_EQ(columns.size(), 7U);
  EXPECT_NEAR(columns.front().time, first_time, 1e-12);
  EXPECT_NEAR(columns.front().time,
              (static_cast<double>(t.length - 1) * 0.5) / kFs, 1e-12);
}
