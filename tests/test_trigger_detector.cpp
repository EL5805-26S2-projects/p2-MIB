/* Pruebas del detector de disparo: pendientes, interpolación sub-muestra,
 * cruces entre bloques, histéresis contra el ruido y huecos en el flujo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que el detector encuentra cada cruce una sola vez y
 * en el instante correcto, procese la señal en un bloque o en muchos
 * (M1-02).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <random>
#include <span>
#include <vector>

#include "dsp/trigger_detector.h"

namespace {

using dsp::trigger_event;
using dsp::trigger_slope;

/// Runs @p detector over @p signal in blocks of @p block samples, starting
/// at absolute index 0, and returns every event found.
std::vector<trigger_event> detect(dsp::trigger_detector& detector,
                                  const std::vector<float>& signal,
                                  std::size_t block) {
  std::vector<trigger_event> events;
  for (std::size_t start = 0; start < signal.size(); start += block) {
    const std::size_t n = std::min(block, signal.size() - start);
    detector.process(std::span<const float>(signal.data() + start, n),
                     static_cast<std::int64_t>(start),
                     [&](const trigger_event& e) { events.push_back(e); });
  }
  return events;
}

/// amplitude * sin(2 pi f n / fs + phase) for n = 0 .. count-1.
std::vector<float> sine(double f, double fs, std::size_t count,
                        double amplitude = 1.0, double phase = 0.0) {
  std::vector<float> s(count);
  for (std::size_t n = 0; n < count; ++n) {
    s[n] = static_cast<float>(
        amplitude * std::sin(2.0 * std::numbers::pi * f * n / fs + phase));
  }
  return s;
}

}  // namespace

// configure() keeps the condition, and turns a negative or NaN
// hysteresis into 0.
TEST(TriggerDetectorTest, ConfigureSanitizesTheHysteresis) {
  dsp::trigger_detector d;
  d.configure(0.25f, trigger_slope::falling, -1.0f);
  EXPECT_FLOAT_EQ(d.level(), 0.25f);
  EXPECT_EQ(d.slope(), trigger_slope::falling);
  EXPECT_FLOAT_EQ(d.hysteresis(), 0.0f);
  d.configure(0.0f, trigger_slope::rising, std::nanf(""));
  EXPECT_FLOAT_EQ(d.hysteresis(), 0.0f);
  EXPECT_FALSE(d.armed());
}

// On a straight ramp the linear interpolation is exact: the ramp
// x[n] = 0.1 n - 1 crosses 0.25 at n = 12.5.
TEST(TriggerDetectorTest, InterpolatesTheCrossingOfARampExactly) {
  std::vector<float> ramp(30);
  for (std::size_t n = 0; n < ramp.size(); ++n) {
    ramp[n] = 0.1f * static_cast<float>(n) - 1.0f;
  }
  dsp::trigger_detector d;
  d.configure(0.25f, trigger_slope::rising, 0.0f);
  const auto events = detect(d, ramp, ramp.size());
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].index, 12);
  EXPECT_NEAR(events[0].fraction, 0.5, 1e-5);
  EXPECT_NEAR(events[0].position(), 12.5, 1e-5);
}

// A sample exactly on the level ends the crossing there (fraction 1).
TEST(TriggerDetectorTest, ASampleOnTheLevelGivesFractionOne) {
  const std::vector<float> s{-1.0f, -0.5f, 0.0f, 0.5f};
  dsp::trigger_detector d;
  d.configure(0.0f, trigger_slope::rising, 0.0f);
  const auto events = detect(d, s, s.size());
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].index, 1);
  EXPECT_DOUBLE_EQ(events[0].fraction, 1.0);
}

// A sine of 1 kHz at 48 kHz crosses 0 upwards once per period, at
// n = k * 48; the rising and falling slopes find their own crossings.
TEST(TriggerDetectorTest, FindsOneCrossingPerPeriodWithEachSlope) {
  const double fs = 48000.0;
  const auto s = sine(1000.0, fs, 4800, 1.0, 0.1);  // 100 periods
  dsp::trigger_detector d;

  d.configure(0.0f, trigger_slope::rising, 0.05f);
  const auto up = detect(d, s, s.size());
  // The phase 0.1 rad puts the first rising zero one period later.
  ASSERT_EQ(up.size(), 99u);
  for (std::size_t k = 0; k < up.size(); ++k) {
    // Exact crossing: 2 pi 1000 n / fs + 0.1 = 2 pi (k + 1).
    const double exact = (k + 1 - 0.1 / (2.0 * std::numbers::pi)) * 48.0;
    EXPECT_NEAR(up[k].position(), exact, 1e-3) << "k = " << k;
  }

  d.configure(0.0f, trigger_slope::falling, 0.05f);
  const auto down = detect(d, s, s.size());
  ASSERT_EQ(down.size(), 100u);
  // Falling zeros: 2 pi 1000 n / fs + 0.1 = pi (2k + 1).
  const double exact0 = (0.5 - 0.1 / (2.0 * std::numbers::pi)) * 48.0;
  EXPECT_NEAR(down[0].position(), exact0, 1e-3);
}

// Splitting the signal in blocks of any size, including 1 sample, finds
// the same crossings at the same positions as one single block.
TEST(TriggerDetectorTest, CrossingsBetweenBlocksAreNotLost) {
  const auto s = sine(733.0, 44100.0, 20000, 0.8, 0.3);
  dsp::trigger_detector d;
  d.configure(0.2f, trigger_slope::rising, 0.1f);
  const auto reference = detect(d, s, s.size());
  ASSERT_GT(reference.size(), 300u);
  for (std::size_t block : {1u, 7u, 60u, 1024u}) {
    d.configure(0.2f, trigger_slope::rising, 0.1f);
    const auto split = detect(d, s, block);
    ASSERT_EQ(split.size(), reference.size()) << "block = " << block;
    for (std::size_t k = 0; k < split.size(); ++k) {
      EXPECT_EQ(split[k].index, reference[k].index);
      EXPECT_DOUBLE_EQ(split[k].fraction, reference[k].fraction);
    }
  }
}

// A slow sine with strong noise wiggles around the level many times per
// edge: without hysteresis it fires several times per period; with a
// hysteresis larger than the noise it fires exactly once per period.
TEST(TriggerDetectorTest, HysteresisRejectsNoiseAroundTheLevel) {
  const double fs = 48000.0;
  auto s = sine(50.0, fs, 48480);  // 50.5 periods
  std::mt19937 rng(1234);
  std::uniform_real_distribution<float> noise(-0.05f, 0.05f);
  for (auto& x : s) {
    x += noise(rng);
  }
  dsp::trigger_detector d;

  d.configure(0.0f, trigger_slope::rising, 0.0f);
  EXPECT_GT(detect(d, s, 512).size(), 60u);  // false triggers

  d.configure(0.0f, trigger_slope::rising, 0.15f);
  const auto events = detect(d, s, 512);
  // Rising zeros at n = 960 k, k = 1 .. 50 (at n = 0 it is not armed yet).
  EXPECT_EQ(events.size(), 50u);
}

// After a crossing the detector waits for the signal to go back past
// L - h: a dip that stays above L - h does not re-arm it.
TEST(TriggerDetectorTest, OnlyRearmsPastTheHysteresisThreshold) {
  const std::vector<float> s{-1.0f, 1.0f, -0.2f, 1.0f, -0.6f, 1.0f};
  dsp::trigger_detector d;
  d.configure(0.0f, trigger_slope::rising, 0.5f);
  const auto events = detect(d, s, s.size());
  ASSERT_EQ(events.size(), 2u);  // -0.2 > -0.5 does not re-arm
  EXPECT_EQ(events[0].index, 0);
  EXPECT_EQ(events[1].index, 4);
}

// A block whose first index does not follow the previous block is a gap:
// no crossing is made up from the last sample before the gap.
TEST(TriggerDetectorTest, AGapInTheIndicesRestartsTheDetector) {
  dsp::trigger_detector d;
  d.configure(0.0f, trigger_slope::rising, 0.0f);
  int count = 0;
  const std::vector<float> low{-1.0f, -1.0f};
  const std::vector<float> high{1.0f, 1.0f};
  d.process(low, 0, [&](const trigger_event&) { ++count; });
  d.process(high, 10, [&](const trigger_event&) { ++count; });  // gap
  EXPECT_EQ(count, 0);
  d.process(low, 12, [&](const trigger_event&) { ++count; });
  d.process(high, 14, [&](const trigger_event&) { ++count; });  // follows
  EXPECT_EQ(count, 1);
}

// A NaN in the signal breaks the stream: the crossing that would need it
// is not reported, and the detector works again afterwards.
TEST(TriggerDetectorTest, NonFiniteSamplesRestartTheDetector) {
  const std::vector<float> s{-1.0f, std::nanf(""), 1.0f, -1.0f, 1.0f};
  dsp::trigger_detector d;
  d.configure(0.0f, trigger_slope::rising, 0.0f);
  const auto events = detect(d, s, s.size());
  ASSERT_EQ(events.size(), 1u);
  EXPECT_EQ(events[0].index, 3);
}

// reset() disarms: a rise right after it is not a crossing.
TEST(TriggerDetectorTest, ResetDisarms) {
  dsp::trigger_detector d;
  d.configure(0.0f, trigger_slope::rising, 0.0f);
  int count = 0;
  const std::vector<float> low{-1.0f};
  const std::vector<float> high{1.0f};
  d.process(low, 0, [&](const trigger_event&) { ++count; });
  EXPECT_TRUE(d.armed());
  d.reset();
  EXPECT_FALSE(d.armed());
  d.process(high, 1, [&](const trigger_event&) { ++count; });
  EXPECT_EQ(count, 0);
}

// set_hysteresis() changes the re-arming threshold but keeps the armed
// state: an armed detector still fires on the next crossing.
TEST(TriggerDetectorTest, SetHysteresisKeepsTheArmedState) {
  dsp::trigger_detector d;
  d.configure(0.0f, trigger_slope::rising, 0.1f);
  int count = 0;
  const std::vector<float> low{-0.5f};
  const std::vector<float> high{0.5f};
  d.process(low, 0, [&](const trigger_event&) { ++count; });
  ASSERT_TRUE(d.armed());
  d.set_hysteresis(0.8f);  // larger than the dip that armed it
  EXPECT_TRUE(d.armed());
  EXPECT_FLOAT_EQ(d.hysteresis(), 0.8f);
  d.process(high, 1, [&](const trigger_event&) { ++count; });
  EXPECT_EQ(count, 1);
}
