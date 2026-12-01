/* Pruebas del osciloscopio del grupo a través de la factory, como lo usa
 * el arnés de evaluación.  Crecen con cada issue del milestone M1.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar el historial de A y B (M1-01): los últimos 10 s se
 * recuperan con cualquier Fs, alineados, y en modo detenido no cambian.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

#include "instruments/factory.h"
#include "instruments/mib_oscilloscope.h"

namespace {

using instruments::channel;
using index_type = dsp::sample_history::index_type;

/// Creates the oscilloscope through the factory, as the evaluation harness
/// does, and gives access to the group's class for the extra operations.
struct scope_under_test {
  std::unique_ptr<instruments::oscilloscope> scope =
      instruments::make_oscilloscope();
  instruments::mib_oscilloscope& mib =
      dynamic_cast<instruments::mib_oscilloscope&>(*scope);
};

/// Value of channel A for absolute index n; channel B gets its negative,
/// so a shift between the channels or a lost sample is detected.
float ramp(index_type n) {
  return static_cast<float>(n % 100000) + 0.5f;
}

/// Pushes the samples [first, first + count) of both channels in blocks of
/// @p block samples, like the instrument thread does.
void push_signal(instruments::oscilloscope& scope, index_type first,
                 std::size_t count, std::size_t block) {
  std::vector<float> a;
  std::vector<float> b;
  for (std::size_t done = 0; done < count;) {
    const std::size_t n = std::min(block, count - done);
    a.resize(n);
    b.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      const index_type k = first + static_cast<index_type>(done + i);
      a[i] = ramp(k);
      b[i] = -ramp(k);
    }
    scope.push(a, b);
    done += n;
  }
}

}  // namespace

// prepare() rejects a sampling rate that is zero, negative or not finite.
TEST(OscilloscopeHistoryTest, PrepareRejectsAnInvalidSampleRate) {
  scope_under_test t;
  EXPECT_THROW(t.scope->prepare(0.0), std::invalid_argument);
  EXPECT_THROW(t.scope->prepare(-48000.0), std::invalid_argument);
  EXPECT_THROW(t.scope->prepare(std::nan("")), std::invalid_argument);
}

// Both histories advance together, and sample n of B is the negative of
// sample n of A: the channels stay aligned index by index.
TEST(OscilloscopeHistoryTest, KeepsBothChannelsAligned) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  push_signal(*t.scope, 0, 30000, 333);
  const auto& a = t.mib.history(channel::a);
  const auto& b = t.mib.history(channel::b);
  ASSERT_EQ(a.end_index(), 30000);
  ASSERT_EQ(b.end_index(), 30000);
  for (index_type n = 0; n < 30000; n += 101) {
    EXPECT_FLOAT_EQ(a.at(n), ramp(n));
    EXPECT_FLOAT_EQ(b.at(n), -ramp(n));
  }
}

// A push of zero samples is allowed and changes nothing.
TEST(OscilloscopeHistoryTest, AcceptsAnEmptyPush) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  t.scope->push({}, {});
  EXPECT_EQ(t.mib.history(channel::a).end_index(), 0);
}

// prepare() discards the signal received before.
TEST(OscilloscopeHistoryTest, PrepareDiscardsThePreviousSignal) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  push_signal(*t.scope, 0, 1000, 256);
  t.scope->prepare(44100.0);
  EXPECT_EQ(t.mib.history(channel::a).end_index(), 0);
  EXPECT_EQ(t.mib.history(channel::b).end_index(), 0);
  EXPECT_DOUBLE_EQ(t.mib.sample_rate(), 44100.0);
}

// While stopped, push() leaves the histories exactly as they were (FR-7).
TEST(OscilloscopeHistoryTest, StoppedPushDoesNotChangeTheHistory) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  push_signal(*t.scope, 0, 5000, 512);

  instruments::scope_settings stopped;
  stopped.running = false;
  t.scope->configure(stopped);
  push_signal(*t.scope, 5000, 5000, 512);

  const auto& a = t.mib.history(channel::a);
  EXPECT_EQ(a.end_index(), 5000);
  EXPECT_FLOAT_EQ(a.at(4999), ramp(4999));
}

// Running again after a stop starts a fresh history, so old and new
// signal are never joined.
TEST(OscilloscopeHistoryTest, RunningAgainStartsAFreshHistory) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  push_signal(*t.scope, 0, 5000, 512);

  instruments::scope_settings settings;
  settings.running = false;
  t.scope->configure(settings);
  settings.running = true;
  t.scope->configure(settings);
  EXPECT_EQ(t.mib.history(channel::a).end_index(), 0);

  push_signal(*t.scope, 0, 100, 100);
  EXPECT_EQ(t.mib.history(channel::a).end_index(), 100);
  EXPECT_FLOAT_EQ(t.mib.history(channel::b).at(99), -ramp(99));
}

// Reconfiguring while running keeps the signal: only a restart clears it.
TEST(OscilloscopeHistoryTest, ConfiguringWhileRunningKeepsTheSignal) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  push_signal(*t.scope, 0, 5000, 512);
  instruments::scope_settings settings;
  settings.seconds_per_division = 2e-3;
  t.scope->configure(settings);
  EXPECT_EQ(t.mib.history(channel::a).end_index(), 5000);
}

// With each sampling rate of the list, after 12 s of signal every sample of
// the last 10 s of both channels can be read back (M1-01, CON-6).
class OscilloscopeHistoryRateTest : public ::testing::TestWithParam<double> {};

TEST_P(OscilloscopeHistoryRateTest, RecoversTheLastTenSecondsOfBothChannels) {
  const double fs = GetParam();
  scope_under_test t;
  t.scope->prepare(fs);

  const auto total = static_cast<std::size_t>(std::ceil(12.0 * fs));
  push_signal(*t.scope, 0, total, 1024);

  const auto ten_seconds = static_cast<std::size_t>(std::ceil(10.0 * fs));
  const auto& a = t.mib.history(channel::a);
  const auto& b = t.mib.history(channel::b);
  const index_type first = a.end_index() - static_cast<index_type>(ten_seconds);
  ASSERT_TRUE(a.contains(first, ten_seconds));
  ASSERT_TRUE(b.contains(first, ten_seconds));
  for (index_type n = first; n < a.end_index(); n += 997) {
    ASSERT_FLOAT_EQ(a.at(n), ramp(n)) << "n = " << n;
    ASSERT_FLOAT_EQ(b.at(n), -ramp(n)) << "n = " << n;
  }
}

INSTANTIATE_TEST_SUITE_P(SampleRates, OscilloscopeHistoryRateTest,
                         ::testing::Values(8000.0, 22050.0, 44100.0, 48000.0,
                                           96000.0, 192000.0));
