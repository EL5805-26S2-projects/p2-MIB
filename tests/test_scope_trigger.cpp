/* Pruebas del disparo del osciloscopio: guarda los eventos del canal
 * fuente con su espaciamiento, entrega el más reciente completable o el
 * primero tras armar, y olvida todo al cambiar de canal fuente.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar la memoria de eventos con la que se arman los
 * cuadros disparados (M1-03).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <vector>

#include "instruments/scope_trigger.h"

namespace {

/// Feeds @p count samples of a sine of frequency @p f to @p trigger.
void feed_sine(instruments::scope_trigger& trigger, double f, double fs,
               std::size_t count, std::int64_t first = 0) {
  std::vector<float> s(count);
  for (std::size_t n = 0; n < count; ++n) {
    const double t = static_cast<double>(first) + static_cast<double>(n);
    s[n] =
        static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * f * t / fs));
  }
  trigger.process(s, first);
}

constexpr double LOWEST = std::numeric_limits<double>::lowest();

}  // namespace

// Without events there is nothing to choose.
TEST(ScopeTriggerTest, NoEventsNoChoice) {
  instruments::scope_trigger t;
  t.prepare(48000.0, 10.5);
  EXPECT_FALSE(t.latest_until(1e9).has_value());
  EXPECT_FALSE(t.first_between(LOWEST, 1e9).has_value());
}

// A 100 Hz sine fires every 480 samples (10 ms > 5 ms spacing), so every
// event is stored; latest_until() returns the newest at or before the
// limit, near a multiple of 480.
TEST(ScopeTriggerTest, LatestUntilReturnsTheNewestCompletableEvent) {
  instruments::scope_trigger t;
  t.prepare(48000.0, 10.5);
  feed_sine(t, 100.0, 48000.0, 48000);
  const auto e = t.latest_until(30000.0);
  ASSERT_TRUE(e.has_value());
  EXPECT_LE(*e, 30000.0);
  EXPECT_GT(*e, 30000.0 - 480.0);
  EXPECT_NEAR(std::fmod(*e, 480.0), 0.0, 0.01);
}

// A 10 kHz sine fires every 4.8 samples, but events are stored at least
// 5 ms (240 samples) apart: consecutive stored events are >= 240 apart.
TEST(ScopeTriggerTest, StoresEventsWithTheMinimumSpacing) {
  instruments::scope_trigger t;
  t.prepare(48000.0, 10.5);
  feed_sine(t, 10000.0, 48000.0, 48000);
  const auto newest = t.latest_until(1e9);
  ASSERT_TRUE(newest.has_value());
  const auto before = t.latest_until(*newest - 0.5);
  ASSERT_TRUE(before.has_value());
  EXPECT_GE(*newest - *before, 240.0);
}

// After arm_from(), only events at or after the arming position count,
// and the first one is returned even if it is close to an older one.
TEST(ScopeTriggerTest, ArmFromIgnoresOlderEvents) {
  instruments::scope_trigger t;
  t.prepare(48000.0, 10.5);
  feed_sine(t, 100.0, 48000.0, 10000);
  t.arm_from(10000.0);
  EXPECT_FALSE(t.first_between(LOWEST, 1e9).has_value());
  feed_sine(t, 100.0, 48000.0, 2000, 10000);
  const auto first = t.first_between(LOWEST, 1e9);
  ASSERT_TRUE(first.has_value());
  EXPECT_GE(*first, 10000.0);
  EXPECT_LT(*first, 10480.0);
}

// Changing the source channel forgets the stored events; changing only the
// level keeps them.
TEST(ScopeTriggerTest, ChangingTheSourceForgetsTheEvents) {
  instruments::scope_trigger t;
  t.prepare(48000.0, 10.5);
  feed_sine(t, 100.0, 48000.0, 9600);
  instruments::trigger_condition c;
  c.level = 0.1f;
  t.configure(c);
  EXPECT_TRUE(t.latest_until(1e9).has_value());
  c.source = instruments::channel::b;
  t.configure(c);
  EXPECT_FALSE(t.latest_until(1e9).has_value());
  EXPECT_EQ(t.source(), instruments::channel::b);
}
