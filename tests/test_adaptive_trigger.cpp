/* Pruebas del disparo adaptativo: la histéresis sigue a la distancia
 * entre el nivel y el extremo de la señal, el suavizado sigue al período,
 * el resultado no depende del tamaño de bloque y se cumple
 * NFR-7 (SNR 20 dB, 50 Hz a 1 kHz, error menor al 10 % del período) con
 * amplitudes grandes y pequeñas.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar la robustez del disparo frente al ruido sin que
 * el usuario ajuste la histéresis (M1-02, NFR-7).
 *
 * Modificación: prueba del período de calentamiento.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que no hay disparos antes de medir una ventana
 * completa (M1-09).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <random>
#include <span>
#include <tuple>
#include <vector>

#include "dsp/adaptive_trigger.h"

namespace {

using dsp::trigger_event;
using dsp::trigger_slope;

constexpr double PI = std::numbers::pi;

/// amplitude * sin(2 pi f n / fs) plus white Gaussian noise for the given
/// SNR (signal power amplitude^2 / 2).  Fixed seed: reproducible.
std::vector<float> noisy_sine(double f, double fs, std::size_t count,
                              double amplitude, double snr_db,
                              unsigned seed = 7) {
  const double sigma =
      std::sqrt(amplitude * amplitude / 2.0 / std::pow(10.0, snr_db / 10.0));
  std::mt19937 rng(seed);
  std::normal_distribution<double> noise(0.0, sigma);
  std::vector<float> s(count);
  for (std::size_t n = 0; n < count; ++n) {
    s[n] = static_cast<float>(amplitude * std::sin(2.0 * PI * f * n / fs) +
                              noise(rng));
  }
  return s;
}

/// Positions (in samples) of the crossings found in @p signal, processed
/// in blocks of @p block samples.
std::vector<double> crossings(dsp::adaptive_trigger& trigger,
                              const std::vector<float>& signal,
                              std::size_t block) {
  std::vector<double> positions;
  for (std::size_t start = 0; start < signal.size(); start += block) {
    const std::size_t n = std::min(block, signal.size() - start);
    trigger.process(
        std::span<const float>(signal.data() + start, n),
        static_cast<std::int64_t>(start),
        [&](const trigger_event& e) { positions.push_back(e.position()); });
  }
  return positions;
}

/// Distance, in periods, from @p position to the nearest true crossing of
/// level L = ratio * A by the clean sine A sin(2 pi f n / fs).
/// Rising crossings are at phase asin(ratio) + 2 pi k; falling ones at
/// pi - asin(ratio) + 2 pi k.
double error_in_periods(double position, double f, double fs, double ratio,
                        trigger_slope slope) {
  const double base = std::asin(ratio);
  const double phase0 = slope == trigger_slope::rising ? base : PI - base;
  // Phase of the detected instant relative to the true crossing, in
  // periods, folded into [-0.5, 0.5).
  const double cycles = (2.0 * PI * f * position / fs - phase0) / (2.0 * PI);
  return std::fabs(cycles - std::round(cycles));
}

}  // namespace

// Before any segment completes, the hysteresis is the minimum given.
TEST(AdaptiveTriggerTest, StartsWithTheMinimumHysteresis) {
  dsp::adaptive_trigger t;
  t.prepare(4800);
  t.configure(0.0f, trigger_slope::rising, 0.5f, 0.002f);
  EXPECT_FLOAT_EQ(t.hysteresis(), 0.002f);
}

// After one window of a clean sine of amplitude A = 0.5, the threshold
// sits halfway between the level and the extreme on the arming side:
// rising at L = 0.2: h = 0.5 (0.2 - (-0.5)) = 0.35;
// falling at L = 0.2: h = 0.5 (0.5 - 0.2) = 0.15.
TEST(AdaptiveTriggerTest, ThresholdIsHalfwayToTheArmingExtreme) {
  const auto s = noisy_sine(100.0, 48000.0, 9600, 0.5, 200.0);  // clean
  dsp::adaptive_trigger t;
  t.prepare(4800);
  t.configure(0.2f, trigger_slope::rising);
  crossings(t, s, 1024);
  EXPECT_NEAR(t.hysteresis(), 0.35f, 2e-3f);
  t.configure(0.2f, trigger_slope::falling);
  EXPECT_NEAR(t.hysteresis(), 0.15f, 2e-3f);
}

// A level beyond the signal's extreme gives a negative distance: the
// hysteresis falls back to the minimum instead of going negative.
TEST(AdaptiveTriggerTest, LevelOutsideTheSignalUsesTheMinimum) {
  dsp::adaptive_trigger t;
  t.prepare(4800);
  t.configure(0.9f, trigger_slope::falling, 0.5f, 0.001f);
  crossings(t, noisy_sine(100.0, 48000.0, 9600, 0.5, 200.0), 512);
  EXPECT_FLOAT_EQ(t.hysteresis(), 0.001f);
}

// Changing the condition keeps the measured excursion: the new hysteresis
// is computed right away from it (falling at 0.2 on a sine of amplitude
// 0.5: h = 0.5 (0.5 - 0.2) = 0.15) instead of dropping to the minimum.
// reset() forgets the excursion.
TEST(AdaptiveTriggerTest, ConfigureKeepsTheMeasuredExcursion) {
  dsp::adaptive_trigger t;
  t.prepare(4800);
  t.configure(0.0f, trigger_slope::rising);
  crossings(t, noisy_sine(100.0, 48000.0, 9600, 0.5, 200.0), 512);
  t.configure(0.2f, trigger_slope::falling);
  EXPECT_NEAR(t.hysteresis(), 0.15f, 2e-3f);
  t.reset();
  EXPECT_FLOAT_EQ(t.hysteresis(), 0.0f);
}

// The smoothing follows the period: M = round(T / 40).  A 50 Hz sine at
// 96 kHz (T = 1920) gets M = 48; a 5 kHz sine at 48 kHz (T = 9.6) gets no
// smoothing, so fast signals keep their full timing precision.
TEST(AdaptiveTriggerTest, SmoothingFollowsThePeriod) {
  dsp::adaptive_trigger slow;
  slow.prepare(9600);
  slow.configure(0.0f, trigger_slope::rising);
  crossings(slow, noisy_sine(50.0, 96000.0, 96000, 0.5, 200.0), 1024);
  EXPECT_EQ(slow.smoothing(), 48u);

  dsp::adaptive_trigger fast;
  fast.prepare(4800);
  fast.configure(0.0f, trigger_slope::rising);
  crossings(fast, noisy_sine(5000.0, 48000.0, 48000, 0.5, 200.0), 1024);
  EXPECT_EQ(fast.smoothing(), 1u);
}

// The delay of the smoothing is undone: on a clean slow sine the crossings
// fall on the exact instants despite M = 48.
TEST(AdaptiveTriggerTest, SmoothingDoesNotBiasTheInstant) {
  const double fs = 96000.0;
  const auto s = noisy_sine(50.0, fs, 96000, 0.5, 200.0);
  dsp::adaptive_trigger t;
  t.prepare(9600);
  t.configure(0.25f, trigger_slope::rising);
  const auto all = crossings(t, s, 4096);
  ASSERT_GT(all.size(), 40u);
  for (std::size_t k = all.size() - 10; k < all.size(); ++k) {
    // 0.5 sin(phase) = 0.25 at phase = pi / 6; error below 1e-3 period.
    EXPECT_LT(error_in_periods(all[k], 50.0, fs, 0.5, trigger_slope::rising),
              1e-3);
  }
}

// The crossings found are the same whatever the block size, because the
// hysteresis changes at fixed sample counts.
TEST(AdaptiveTriggerTest, ResultDoesNotDependOnTheBlockSize) {
  const auto s = noisy_sine(330.0, 44100.0, 44100, 0.7, 20.0);
  dsp::adaptive_trigger t;
  t.prepare(4410);
  t.configure(0.1f, trigger_slope::rising);
  const auto reference = crossings(t, s, s.size());
  for (std::size_t block : {1u, 64u, 1000u}) {
    t.prepare(4410);
    t.configure(0.1f, trigger_slope::rising);
    const auto split = crossings(t, s, block);
    ASSERT_EQ(split.size(), reference.size()) << "block = " << block;
    for (std::size_t k = 0; k < split.size(); ++k) {
      EXPECT_DOUBLE_EQ(split[k], reference[k]);
    }
  }
}

// NFR-7: sines from 50 Hz to 1 kHz with SNR 20 dB, large and small
// amplitude, both slopes, levels at 0 and +-0.5 A (the edges of the
// central half of the excursion).  After the first window
// (0.1 s) every crossing is within 10 % of a period of the true one, and
// there is exactly one crossing per period (no false or missed triggers).
using nfr7_case = std::tuple<double /*fs*/, double /*f*/, double /*A*/,
                             double /*level ratio*/, trigger_slope>;

class AdaptiveTriggerNoiseTest : public ::testing::TestWithParam<nfr7_case> {};

TEST_P(AdaptiveTriggerNoiseTest, MeetsNfr7) {
  const auto [fs, f, amplitude, ratio, slope] = GetParam();
  const auto s =
      noisy_sine(f, fs, static_cast<std::size_t>(1.1 * fs), amplitude, 20.0);
  dsp::adaptive_trigger t;
  t.prepare(static_cast<std::size_t>(0.1 * fs));
  t.configure(static_cast<float>(ratio * amplitude), slope);

  const auto all = crossings(t, s, 2048);
  // Skip the first window, while the excursion is still being measured.
  const double warmup = 0.1 * fs;
  std::vector<double> events;
  std::copy_if(all.begin(), all.end(), std::back_inserter(events),
               [&](double p) { return p >= warmup; });

  const double period = fs / f;
  const double expected = (s.size() - warmup) / period;
  ASSERT_GE(events.size(), static_cast<std::size_t>(expected) - 1);
  ASSERT_LE(events.size(), static_cast<std::size_t>(expected) + 1);
  for (const double p : events) {
    EXPECT_LT(error_in_periods(p, f, fs, ratio, slope), 0.10)
        << "position " << p;
  }
  for (std::size_t k = 1; k < events.size(); ++k) {
    EXPECT_GT(events[k] - events[k - 1], 0.5 * period);  // no double trigger
  }
}

INSTANTIATE_TEST_SUITE_P(
    Nfr7, AdaptiveTriggerNoiseTest,
    ::testing::Values(
        nfr7_case{48000.0, 50.0, 1.0, 0.0, trigger_slope::rising},
        nfr7_case{48000.0, 50.0, 0.01, 0.5, trigger_slope::rising},
        nfr7_case{48000.0, 200.0, 0.5, -0.5, trigger_slope::falling},
        nfr7_case{48000.0, 100.0, 1.0, 0.5, trigger_slope::falling},
        nfr7_case{48000.0, 1000.0, 1.0, 0.5, trigger_slope::falling},
        nfr7_case{44100.0, 50.0, 0.3, -0.5, trigger_slope::rising},
        nfr7_case{44100.0, 440.0, 0.01, 0.0, trigger_slope::falling},
        nfr7_case{44100.0, 1000.0, 0.8, 0.5, trigger_slope::rising},
        nfr7_case{96000.0, 120.0, 0.05, 0.5, trigger_slope::falling},
        nfr7_case{96000.0, 50.0, 1.0, -0.5, trigger_slope::rising},
        nfr7_case{96000.0, 700.0, 0.5, -0.5, trigger_slope::rising},
        nfr7_case{96000.0, 1000.0, 0.5, 0.5, trigger_slope::falling}));

// During the first window (warm-up) no crossing is reported, even with
// noise and h = 0; afterwards they are.  A 500 Hz sine at 48 kHz crosses
// every 96 samples, so the first 4800 samples would hold 50 crossings.
TEST(AdaptiveTriggerTest, ReportsNothingDuringTheWarmUp) {
  const auto s = noisy_sine(500.0, 48000.0, 9600, 0.5, 20.0);
  dsp::adaptive_trigger t;
  t.prepare(4800);
  t.configure(0.0f, trigger_slope::rising);
  EXPECT_FALSE(t.warmed_up());
  const auto all = crossings(t, s, 256);
  ASSERT_FALSE(all.empty());
  EXPECT_GE(all.front(), 4800.0 - 1.0);
  EXPECT_TRUE(t.warmed_up());
  t.reset();
  EXPECT_FALSE(t.warmed_up());
}
