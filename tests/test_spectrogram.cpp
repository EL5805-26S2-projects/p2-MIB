/* Pruebas de aceptación del espectrograma por su interfaz pública.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #43 (NFR-17 a NFR-21): evaluar calibración, resolución,
 * cadencia, continuidad, alineación y eventos breves con la factory.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "app/spectrogram_link.h"
#include "app/spectrogram_reducer.h"
#include "dsp/analysis_window.h"
#include "dsp/frequency_grid.h"
#include "instruments/factory.h"
#include "instruments/spectrogram.h"

namespace {

using instruments::spectrogram;
using instruments::spectrogram_column;
using instruments::spectrogram_settings;

struct tone {
  double amplitude;
  double frequency;
  double phase = 0.3;
};

struct timing {
  std::size_t length;
  double hop_samples;
};

timing timing_of(double window_seconds, double overlap, double sample_rate) {
  const auto length = static_cast<std::size_t>(
      std::max(static_cast<double>(dsp::analysis_window::MIN_LENGTH),
               std::round(window_seconds * sample_rate)));
  return {length, std::max(1.0, (1.0 - overlap) * static_cast<double>(length))};
}

std::size_t expected_columns(std::size_t samples, const timing& t) {
  std::size_t count = 0;
  while (static_cast<std::int64_t>(
             std::llround(static_cast<double>(count) * t.hop_samples)) +
             static_cast<std::int64_t>(t.length) <=
         static_cast<std::int64_t>(samples)) {
    ++count;
  }
  return count;
}

template <typename Fill>
std::vector<spectrogram_column> push_signal(spectrogram& instrument,
                                            std::size_t sample_count,
                                            Fill&& fill) {
  constexpr std::size_t CHUNK = 733;
  std::vector<spectrogram_column> columns;
  std::vector<spectrogram_column> batch;
  std::vector<float> a(CHUNK);
  std::vector<float> b(CHUNK);
  for (std::size_t offset = 0; offset < sample_count;) {
    const std::size_t count = std::min(CHUNK, sample_count - offset);
    for (std::size_t i = 0; i < count; ++i) {
      fill(offset + i, a[i], b[i]);
    }
    instrument.push(std::span<const float>(a.data(), count),
                    std::span<const float>(b.data(), count));
    instrument.render(batch);
    columns.insert(columns.end(), std::make_move_iterator(batch.begin()),
                   std::make_move_iterator(batch.end()));
    offset += count;
  }
  return columns;
}

std::vector<spectrogram_column> tone_columns(
    spectrogram& instrument, double sample_rate, std::size_t sample_count,
    const std::vector<tone>& channel_a,
    const std::vector<tone>& channel_b = {}) {
  return push_signal(
      instrument, sample_count, [=](std::size_t n, float& a, float& b) {
        const auto sample = [=](const std::vector<tone>& tones) {
          double value = 0.0;
          const double time = static_cast<double>(n) / sample_rate;
          for (const tone& t : tones) {
            value +=
                t.amplitude *
                std::cos(2.0 * std::numbers::pi * t.frequency * time + t.phase);
          }
          return static_cast<float>(value);
        };
        a = sample(channel_a);
        b = sample(channel_b);
      });
}

std::size_t nearest(std::span<const double> frequencies, double target) {
  std::size_t best = 0;
  for (std::size_t i = 1; i < frequencies.size(); ++i) {
    if (std::abs(frequencies[i] - target) <
        std::abs(frequencies[best] - target)) {
      best = i;
    }
  }
  return best;
}

double magnitude_error_db(float magnitude, double expected) {
  if (!(magnitude > 0.0f)) {
    return INFINITY;
  }
  return 20.0 * std::log10(static_cast<double>(magnitude) / expected);
}

dsp::frequency_grid grid_for(const spectrogram_settings& settings,
                             double sample_rate) {
  dsp::frequency_view view;
  view.width = settings.width;
  view.low_frequency = settings.low_frequency;
  view.high_frequency = settings.high_frequency;
  view.axis = settings.axis;
  return dsp::frequency_grid(view, sample_rate);
}

spectrogram_column last_column(std::vector<spectrogram_column>& columns) {
  if (columns.empty()) {
    return {};
  }
  return std::move(columns.back());
}

TEST(SpectrogramAcceptance, CalibratesSinesAcrossRatesAndFrequencyAxes) {
  constexpr std::array<double, 4> SAMPLE_RATES{32000.0, 44100.0, 96000.0,
                                               192000.0};
  constexpr double AMPLITUDE = 0.35;
  std::size_t passed = 0;
  std::size_t cases = 0;

  for (const double fs : SAMPLE_RATES) {
    const std::array<double, 4> frequencies{20.0, 200.0, 0.2 * fs, 0.45 * fs};
    for (const double frequency : frequencies) {
      const double window_seconds = std::max(0.04, 4.0 / frequency);
      const double resolution =
          dsp::analysis_window::resolution_of(window_seconds);
      const double half_span = std::max(4.0 * resolution, frequency * 0.01);
      for (const auto axis : {instruments::frequency_axis::linear,
                              instruments::frequency_axis::logarithmic}) {
        ++cases;
        spectrogram_settings settings;
        settings.width = frequency < 100.0 ? 256 : 128;
        settings.low_frequency =
            axis == instruments::frequency_axis::logarithmic
                ? std::max(1.0, frequency - half_span)
                : std::max(0.0, frequency - half_span);
        settings.high_frequency = std::min(fs / 2.0, frequency + half_span);
        settings.axis = axis;
        settings.window_seconds = window_seconds;
        settings.overlap = 0.75;
        settings.visible = {true, false};

        auto dut = instruments::make_spectrogram();
        dut->prepare(fs);
        dut->configure(settings);
        const std::size_t count = static_cast<std::size_t>(
            std::ceil(std::max(0.6, 5.0 * window_seconds) * fs));
        auto columns = tone_columns(*dut, fs, count, {{AMPLITUDE, frequency}});
        if (columns.empty()) {
          continue;
        }
        const spectrogram_column last = last_column(columns);
        const dsp::frequency_grid grid = grid_for(settings, fs);
        const auto& magnitudes = last.magnitudes[0];
        if (magnitudes.size() != grid.size() || magnitudes.empty()) {
          continue;
        }
        const std::size_t center = nearest(grid.points(), frequency);
        const std::size_t first = center > 3 ? center - 3 : 0;
        const std::size_t end = std::min(center + 4, magnitudes.size());
        const float peak = *std::max_element(
            magnitudes.begin() + static_cast<std::ptrdiff_t>(first),
            magnitudes.begin() + static_cast<std::ptrdiff_t>(end));
        if (std::abs(magnitude_error_db(peak, AMPLITUDE)) <= 1.0) {
          ++passed;
        }
      }
    }
  }

  RecordProperty("calibration_cases", cases);
  RecordProperty("calibration_passed", passed);
  EXPECT_GE(passed, static_cast<std::size_t>(std::ceil(0.9 * cases)))
      << passed << '/' << cases << " calibration cases passed";
}

TEST(SpectrogramAcceptance, ResolvesTwoTonesOnLinearAndLogAxes) {
  constexpr std::array<double, 3> SAMPLE_RATES{32000.0, 48000.0, 96000.0};
  constexpr std::array<std::size_t, 3> WIDTHS{128, 256, 512};
  constexpr std::array<double, 2> WINDOWS{0.04, 0.08};
  constexpr double FIRST_TONE = 1000.0;
  constexpr double AMPLITUDE = 0.4;
  std::size_t passed = 0;
  std::size_t cases = 0;

  for (std::size_t r = 0; r < SAMPLE_RATES.size(); ++r) {
    const double fs = SAMPLE_RATES[r];
    for (const std::size_t width : WIDTHS) {
      for (const double window_seconds : WINDOWS) {
        for (const auto axis : {instruments::frequency_axis::linear,
                                instruments::frequency_axis::logarithmic}) {
          spectrogram_settings settings;
          settings.width = width;
          settings.low_frequency = 800.0;
          settings.high_frequency = 1400.0;
          settings.axis = axis;
          settings.window_seconds = window_seconds;
          settings.overlap = 0.75;
          settings.visible = {true, false};

          auto dut = instruments::make_spectrogram();
          dut->prepare(fs);
          dut->configure(settings);
          const double delta = dut->resolution_of(window_seconds);
          const std::vector<spectrogram_column> columns = tone_columns(
              *dut, fs, static_cast<std::size_t>(0.4 * fs),
              {{AMPLITUDE, FIRST_TONE}, {AMPLITUDE, FIRST_TONE + delta}});
          if (columns.empty() || delta > 4.0 / window_seconds) {
            ++cases;
            continue;
          }
          const dsp::frequency_grid grid = grid_for(settings, fs);
          const auto& frequencies = grid.points();
          const std::size_t midpoint =
              nearest(frequencies, FIRST_TONE + delta / 2.0);
          const std::size_t first_edge =
              nearest(frequencies, FIRST_TONE - 0.4 * delta);
          const std::size_t last_edge =
              nearest(frequencies, FIRST_TONE + 1.4 * delta);
          if (first_edge >= midpoint || midpoint >= last_edge) {
            ++cases;
            continue;
          }
          for (const spectrogram_column& column : columns) {
            ++cases;
            const auto& magnitudes = column.magnitudes[0];
            if (magnitudes.size() != grid.size()) {
              continue;
            }
            const auto left = std::max_element(
                magnitudes.begin() + static_cast<std::ptrdiff_t>(first_edge),
                magnitudes.begin() + static_cast<std::ptrdiff_t>(midpoint));
            const auto right = std::max_element(
                magnitudes.begin() + static_cast<std::ptrdiff_t>(midpoint),
                magnitudes.begin() +
                    static_cast<std::ptrdiff_t>(last_edge + 1));
            const std::size_t left_index =
                static_cast<std::size_t>(left - magnitudes.begin());
            const std::size_t right_index =
                static_cast<std::size_t>(right - magnitudes.begin());
            if (left_index >= right_index || right_index - left_index < 2) {
              continue;
            }
            const float dip = *std::min_element(
                magnitudes.begin() +
                    static_cast<std::ptrdiff_t>(left_index + 1),
                magnitudes.begin() + static_cast<std::ptrdiff_t>(right_index));
            if (dip > 0.0f && *left > 0.0f && *right > 0.0f &&
                20.0 * std::log10(static_cast<double>(dip) /
                                  std::min(*left, *right)) <=
                    -3.0) {
              ++passed;
            }
          }
        }
      }
    }
  }

  RecordProperty("resolution_cases", cases);
  RecordProperty("resolution_passed", passed);
  EXPECT_GE(passed, static_cast<std::size_t>(std::ceil(0.9 * cases)))
      << passed << '/' << cases << " resolution cases passed";
}

TEST(SpectrogramAcceptance, KeepsOneColumnPerHopThroughReconfiguration) {
  constexpr std::array<double, 5> SAMPLE_RATES{8000.0, 32000.0, 44100.0,
                                               96000.0, 192000.0};
  constexpr std::array<std::size_t, 2> WIDTHS{128, 512};
  std::size_t passed_intervals = 0;
  std::size_t total_intervals = 0;
  std::size_t passed_counts = 0;

  for (std::size_t r = 0; r < SAMPLE_RATES.size(); ++r) {
    const double fs = SAMPLE_RATES[r];
    for (const std::size_t width : WIDTHS) {
      auto dut = instruments::make_spectrogram();
      dut->prepare(fs);
      spectrogram_settings settings;
      settings.width = width;
      settings.low_frequency = 0.0;
      settings.high_frequency = fs / 2.0;
      settings.visible = {true, false};
      settings.window_seconds = 0.04;
      settings.overlap = 0.5;
      dut->configure(settings);

      std::vector<spectrogram_column> columns;
      const std::size_t first_samples = static_cast<std::size_t>(0.25 * fs);
      auto first =
          push_signal(*dut, first_samples, [](std::size_t, float& a, float& b) {
            a = 0.0F;
            b = 0.0F;
          });
      columns.insert(columns.end(), std::make_move_iterator(first.begin()),
                     std::make_move_iterator(first.end()));
      const std::size_t first_count = columns.size();
      if (first_count ==
          expected_columns(first_samples, timing_of(settings.window_seconds,
                                                    settings.overlap, fs))) {
        ++passed_counts;
      }

      const std::array<std::pair<double, double>, 2> changes{
          {{0.025, 0.9}, {0.06, 0.0}}};
      std::array<std::size_t, 3> boundaries{0, 0, 0};
      std::array<double, 3> hops{};
      hops[0] =
          timing_of(settings.window_seconds, settings.overlap, fs).hop_samples /
          fs;
      for (std::size_t phase = 0; phase < changes.size(); ++phase) {
        settings.window_seconds = changes[phase].first;
        settings.overlap = changes[phase].second;
        dut->configure(settings);
        boundaries[phase + 1] = columns.size();
        hops[phase + 1] =
            timing_of(settings.window_seconds, settings.overlap, fs)
                .hop_samples /
            fs;
        auto next = push_signal(*dut, static_cast<std::size_t>(0.25 * fs),
                                [](std::size_t, float& a, float& b) {
                                  a = 0.0F;
                                  b = 0.0F;
                                });
        columns.insert(columns.end(), std::make_move_iterator(next.begin()),
                       std::make_move_iterator(next.end()));
      }

      const double sample_period = 1.0 / fs;
      for (std::size_t k = 1; k < columns.size(); ++k) {
        ++total_intervals;
        const std::size_t phase = k < boundaries[1]   ? 0
                                  : k < boundaries[2] ? 1
                                                      : 2;
        if (columns[k].time > columns[k - 1].time &&
            std::abs((columns[k].time - columns[k - 1].time) - hops[phase]) <=
                sample_period) {
          ++passed_intervals;
        }
      }
    }
  }

  RecordProperty("cadence_intervals", total_intervals);
  RecordProperty("cadence_passed", passed_intervals);
  RecordProperty("static_count_cases", SAMPLE_RATES.size() * WIDTHS.size());
  RecordProperty("static_count_passed", passed_counts);
  EXPECT_GE(passed_intervals,
            static_cast<std::size_t>(std::ceil(0.9 * total_intervals)));
  EXPECT_EQ(passed_counts, SAMPLE_RATES.size() * WIDTHS.size());
}

TEST(SpectrogramAcceptance, AlignsToneOnsetsWithinWindowAndHopBound) {
  constexpr std::array<double, 4> SAMPLE_RATES{16000.0, 44100.0, 96000.0,
                                               192000.0};
  constexpr std::array<double, 2> WINDOWS{0.04, 0.1};
  constexpr std::array<double, 2> OVERLAPS{0.5, 0.9};
  constexpr double ONSET = 0.2;
  constexpr double FREQUENCY = 1200.0;
  constexpr double AMPLITUDE = 0.5;
  std::size_t passed = 0;
  std::size_t cases = 0;

  for (const double fs : SAMPLE_RATES) {
    for (const double window_seconds : WINDOWS) {
      for (const double overlap : OVERLAPS) {
        ++cases;
        spectrogram_settings settings;
        settings.width = 256;
        settings.low_frequency = 900.0;
        settings.high_frequency = 1500.0;
        settings.window_seconds = window_seconds;
        settings.overlap = overlap;
        settings.visible = {true, false};
        auto dut = instruments::make_spectrogram();
        dut->prepare(fs);
        dut->configure(settings);
        const std::size_t onset_sample =
            static_cast<std::size_t>(std::llround(ONSET * fs));
        const auto columns = push_signal(
            *dut, static_cast<std::size_t>(0.7 * fs),
            [=](std::size_t n, float& a, float& b) {
              b = 0.0F;
              a = n < onset_sample
                      ? 0.0F
                      : static_cast<float>(
                            AMPLITUDE *
                            std::cos(2.0 * std::numbers::pi * FREQUENCY *
                                         static_cast<double>(n - onset_sample) /
                                         fs +
                                     0.3));
            });
        const dsp::frequency_grid grid = grid_for(settings, fs);
        const std::size_t center = nearest(grid.points(), FREQUENCY);
        const double hop =
            timing_of(window_seconds, overlap, fs).hop_samples / fs;
        const double upper_bound = ONSET + window_seconds / 2.0 + hop;
        bool aligned = false;
        for (const spectrogram_column& column : columns) {
          const auto& magnitude = column.magnitudes[0];
          if (magnitude.size() != grid.size()) {
            continue;
          }
          const std::size_t first = center > 3 ? center - 3 : 0;
          const std::size_t end = std::min(center + 4, magnitude.size());
          const float peak = *std::max_element(
              magnitude.begin() + static_cast<std::ptrdiff_t>(first),
              magnitude.begin() + static_cast<std::ptrdiff_t>(end));
          if (std::abs(magnitude_error_db(peak, AMPLITUDE)) <= 1.0) {
            aligned = column.time >= ONSET && column.time <= upper_bound;
            break;
          }
        }
        if (aligned) {
          ++passed;
        }
      }
    }
  }

  RecordProperty("alignment_cases", cases);
  RecordProperty("alignment_passed", passed);
  EXPECT_GE(passed, static_cast<std::size_t>(std::ceil(0.9 * cases)))
      << passed << '/' << cases << " alignment cases passed";
}

TEST(SpectrogramAcceptance, BriefToneSurvivesMaximumPerPixelReduction) {
  constexpr double FS = 48000.0;
  constexpr double FREQUENCY = 1000.0;
  constexpr double AMPLITUDE = 0.5;
  constexpr double WINDOW = 0.04;
  constexpr double ONSET = 0.2;
  spectrogram_settings settings;
  settings.width = 128;
  settings.low_frequency = 800.0;
  settings.high_frequency = 1200.0;
  settings.window_seconds = WINDOW;
  settings.overlap = 0.75;
  settings.visible = {true, false};
  auto dut = instruments::make_spectrogram();
  dut->prepare(FS);
  dut->configure(settings);
  const std::size_t first = static_cast<std::size_t>(ONSET * FS);
  const std::size_t last = first + static_cast<std::size_t>(WINDOW * FS);
  const auto columns = push_signal(
      *dut, static_cast<std::size_t>(0.6 * FS),
      [=](std::size_t n, float& a, float& b) {
        b = 0.0F;
        a = n >= first && n < last
                ? static_cast<float>(
                      AMPLITUDE * std::cos(2.0 * std::numbers::pi * FREQUENCY *
                                           static_cast<double>(n - first) / FS))
                : 0.0F;
      });
  ASSERT_GT(columns.size(), 8U);

  app::spectrogram_reducer reducer;
  const app::spectrogram_display display{1.0, 8};
  reducer.configure(display);
  reducer.set_visible({true, false});
  reducer.append(columns);
  app::spectrogram_frame frame;
  reducer.build(frame);
  ASSERT_EQ(frame.time_bins, 8U);
  const dsp::frequency_grid grid = grid_for(settings, FS);
  const std::size_t point = nearest(grid.points(), FREQUENCY);
  float peak = 0.0F;
  for (std::size_t pixel = 0; pixel < frame.time_bins; ++pixel) {
    peak = std::max(
        peak, frame.magnitudes[0][pixel * frame.frequency_points + point]);
  }
  EXPECT_NEAR(magnitude_error_db(peak, AMPLITUDE), 0.0, 1.0);
}

}  // namespace
