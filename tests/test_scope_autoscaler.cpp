/* Pruebas de la autoescala: medición de excursión y período, escalas 1-2-5
 * dentro de los rangos y NFR-8 con varias formas de onda, frecuencias,
 * amplitudes y Fs.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar FR-9 y NFR-8 (M1-06).
 */

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <vector>

#include "instruments/scope_autoscaler.h"
#include "instruments/scope_scales.h"

namespace {

using instruments::channel;
using instruments::scope_settings;

constexpr double PI = std::numbers::pi;

/// Periodic waveforms of period 1 (argument in cycles), amplitude 1.
double sine_wave(double cycles) {
  return std::sin(2.0 * PI * cycles);
}
double square_wave(double cycles) {
  return cycles - std::floor(cycles) < 0.5 ? 1.0 : -1.0;
}
double triangle_wave(double cycles) {
  const double x = cycles - std::floor(cycles);
  return x < 0.5 ? 4.0 * x - 1.0 : 3.0 - 4.0 * x;
}
/// Fundamental plus a strong third harmonic: a waveform with a dip near
/// each peak, to check that the period is still found once per cycle.
double harmonic_wave(double cycles) {
  return 0.7 * std::sin(2.0 * PI * cycles) +
         0.3 * std::sin(2.0 * PI * 3.0 * cycles);
}

/// Histories of A and B filled with 0.5 s of the given signals.
std::array<dsp::sample_history, 2> make_histories(
    double fs, const std::function<double(double)>& a,
    const std::function<double(double)>& b) {
  std::array<dsp::sample_history, 2> h;
  const auto count = static_cast<std::size_t>(0.5 * fs);
  std::vector<float> sa(count);
  std::vector<float> sb(count);
  for (std::size_t n = 0; n < count; ++n) {
    const double t = static_cast<double>(n) / fs;
    sa[n] = static_cast<float>(a(t));
    sb[n] = static_cast<float>(b(t));
  }
  for (auto& x : h) {
    x.reserve(count);
  }
  h[0].push(sa);
  h[1].push(sb);
  return h;
}

/// Checks the three conditions of NFR-8 on channel A for a signal of
/// frequency f with extremes [lo, hi].
void expect_nfr8(const scope_settings& s, double f, double lo, double hi) {
  const double v = hi - lo;
  const double fill =
      v / (instruments::VERTICAL_DIVISIONS * s.fs_per_division[0]);
  EXPECT_GE(fill, 0.3);
  EXPECT_LE(fill, 0.8);
  const double periods =
      instruments::HORIZONTAL_DIVISIONS * s.seconds_per_division * f;
  EXPECT_GE(periods, 2.0);
  EXPECT_LE(periods, 6.0);
  const double middle = 0.5 * (hi + lo);
  EXPECT_LE(std::fabs(s.trigger.level - middle), 0.25 * v);
  EXPECT_TRUE(instruments::vertical_scales().contains(s.fs_per_division[0]));
  EXPECT_TRUE(instruments::time_scales().contains(s.seconds_per_division));
}

}  // namespace

// The extent of a sine with offset is [offset - A, offset + A].
TEST(ScopeAutoscalerTest, MeasuresTheExtent) {
  const auto h = make_histories(
      48000.0, [](double t) { return 0.1 + 0.3 * sine_wave(100.0 * t); },
      [](double) { return 0.0; });
  const auto e = instruments::scope_autoscaler::measure_extent(h[0], 12000);
  ASSERT_TRUE(e.has_value());
  EXPECT_NEAR(e->minimum, -0.2f, 1e-3f);
  EXPECT_NEAR(e->maximum, 0.4f, 1e-3f);
  EXPECT_NEAR(e->middle(), 0.1f, 1e-3f);
}

// The period of a 440 Hz sine at 48 kHz is 48000 / 440 samples.
TEST(ScopeAutoscalerTest, MeasuresThePeriod) {
  const auto h = make_histories(
      48000.0, [](double t) { return 0.5 * sine_wave(440.0 * t); },
      [](double) { return 0.0; });
  const auto e = instruments::scope_autoscaler::measure_extent(h[0], 12000);
  const auto p = instruments::scope_autoscaler::measure_period(h[0], 12000, *e);
  ASSERT_TRUE(p.has_value());
  EXPECT_NEAR(*p, 48000.0 / 440.0, 0.01);
}

// Without signal (empty or silent) nothing changes.
TEST(ScopeAutoscalerTest, SilenceKeepsTheSettings) {
  const instruments::scope_autoscaler autoscaler;
  scope_settings current;
  current.fs_per_division = {0.2, 0.05};
  const auto h = make_histories(
      48000.0, [](double) { return 0.0; }, [](double) { return 0.0; });
  const auto p = autoscaler.propose(h, 48000.0, current);
  EXPECT_DOUBLE_EQ(p.fs_per_division[0], 0.2);
  EXPECT_DOUBLE_EQ(p.fs_per_division[1], 0.05);
  EXPECT_DOUBLE_EQ(p.seconds_per_division, current.seconds_per_division);
}

// A hidden channel keeps its scale; the proposal only touches visible ones.
TEST(ScopeAutoscalerTest, HiddenChannelsKeepTheirScale) {
  const instruments::scope_autoscaler autoscaler;
  scope_settings current;
  current.visible = {true, false};
  current.fs_per_division = {0.1, 0.02};
  const auto h = make_histories(
      48000.0, [](double t) { return 0.8 * sine_wave(200.0 * t); },
      [](double t) { return 0.8 * sine_wave(200.0 * t); });
  const auto p = autoscaler.propose(h, 48000.0, current);
  EXPECT_DOUBLE_EQ(p.fs_per_division[1], 0.02);
  EXPECT_NE(p.fs_per_division[0], 0.1);
}

// The trace is centred: vertical_position = -middle / scale, so the middle
// of the excursion is drawn at the centre of the screen.
TEST(ScopeAutoscalerTest, CentresTheTrace) {
  const instruments::scope_autoscaler autoscaler;
  const auto h = make_histories(
      48000.0, [](double t) { return 0.3 + 0.1 * sine_wave(500.0 * t); },
      [](double) { return 0.0; });
  const auto p = autoscaler.propose(h, 48000.0, scope_settings{});
  EXPECT_NEAR(0.3 / p.fs_per_division[0] + p.vertical_position[0], 0.0, 0.02);
}

// The trigger source decides the period and the level: with the source on
// B, the level is the middle of B.
TEST(ScopeAutoscalerTest, UsesTheTriggerSource) {
  const instruments::scope_autoscaler autoscaler;
  scope_settings current;
  current.trigger.source = channel::b;
  const auto h = make_histories(
      48000.0, [](double t) { return 0.5 * sine_wave(1000.0 * t); },
      [](double t) { return -0.2 + 0.1 * sine_wave(100.0 * t); });
  const auto p = autoscaler.propose(h, 48000.0, current);
  EXPECT_NEAR(p.trigger.level, -0.2f, 2e-3f);
  const double periods = 10.0 * p.seconds_per_division * 100.0;
  EXPECT_GE(periods, 2.0);
  EXPECT_LE(periods, 6.0);
}

// NFR-8: periodic signals of 20 Hz to 10 kHz, amplitude 0.01 to 1 FS, four
// waveforms and three sampling rates, all within the limits.
TEST(ScopeAutoscalerTest, MeetsNfr8) {
  const instruments::scope_autoscaler autoscaler;
  const std::function<double(double)> shapes[] = {sine_wave, square_wave,
                                                  triangle_wave, harmonic_wave};
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    for (double f :
         {20.0, 37.0, 100.0, 440.0, 1000.0, 3000.0, 7000.0, 10000.0}) {
      for (double amplitude : {0.01, 0.07, 0.3, 1.0}) {
        for (std::size_t w = 0; w < 4; ++w) {
          const auto& shape = shapes[w];
          const auto h = make_histories(
              fs, [&](double t) { return amplitude * shape(f * t); },
              [](double) { return 0.0; });
          const auto e = instruments::scope_autoscaler::measure_extent(
              h[0], static_cast<std::size_t>(0.25 * fs));
          scope_settings current;
          current.visible = {true, false};
          const auto p = autoscaler.propose(h, fs, current);
          SCOPED_TRACE(::testing::Message()
                       << "fs " << fs << ", f " << f << ", A " << amplitude
                       << ", shape " << w);
          expect_nfr8(p, f, e->minimum, e->maximum);
        }
      }
    }
  }
}
