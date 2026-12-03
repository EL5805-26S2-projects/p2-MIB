/* Pruebas de la compuerta de cuadros disparados del analizador: ventana
 * posterior al cruce, cuadro más reciente en modo normal sin repetir
 * eventos, modo único con rearmado, canal fuente y cambios de ajustes.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15), con los eventos de scope_trigger: reemplaza las
 * pruebas de la primera versión, escritas para una cola FIFO de eventos.
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "instruments/spectrum_frame_gate.h"

namespace {

using instruments::channel;
using instruments::slope;
using instruments::spectrum_frame_gate;
using instruments::spectrum_trigger_mode;
using instruments::trigger_condition;

// At 1 kHz the adaptive trigger warms up in 100 samples (0.1 s) and stores
// events at least 5 samples apart, so short synthetic signals suffice.
constexpr double FS = 1000.0;
constexpr double HISTORY_SECONDS = 2.0;
// Samples after which the trigger reports crossings.
constexpr std::int64_t WARM_UP = 200;
// Half period of the square waves: rising edges every 2 * HALF samples.
constexpr std::size_t HALF = 10;
constexpr std::size_t N = 30;

trigger_condition rising(channel source = channel::a, float level = 0.0F) {
  return trigger_condition{source, level, slope::rising};
}

/// Square wave from -1 to +1: sample i is high when (i / HALF) is odd, so
/// the rising edges (first high sample) are at HALF, 3 HALF, 5 HALF...
std::vector<float> square(std::size_t count, std::int64_t first = 0) {
  std::vector<float> x(count);
  for (std::size_t i = 0; i < count; ++i) {
    const auto n = static_cast<std::size_t>(first) + i;
    x[i] = (n / HALF) % 2 == 1 ? 1.0F : -1.0F;
  }
  return x;
}

/// Whether sample @p n of square() is the first one after a rising edge.
bool is_rise(std::int64_t n) {
  const auto k = static_cast<std::size_t>(n);
  return k % (2 * HALF) == HALF;
}

/// Gate prepared at FS, fed WARM_UP samples of the square wave in channel A
/// in the off mode, and then switched to @p mode, which arms it from
/// WARM_UP.
struct fixture {
  spectrum_frame_gate gate;
  std::int64_t end = 0;

  explicit fixture(spectrum_trigger_mode mode,
                   trigger_condition condition = rising()) {
    gate.prepare(FS, HISTORY_SECONDS);
    gate.configure(spectrum_trigger_mode::off, condition, 0);
    feed(static_cast<std::size_t>(WARM_UP));
    gate.configure(mode, condition, end);
  }

  /// Feeds @p count more samples of the square wave in A (B stays low).
  void feed(std::size_t count) {
    const auto a = square(count, end);
    const std::vector<float> b(count, -1.0F);
    gate.process(a, b, end);
    end += static_cast<std::int64_t>(count);
  }
};

TEST(SpectrumFrameGate, OffProducesNoWindow) {
  fixture f(spectrum_trigger_mode::off);
  f.feed(200);
  EXPECT_FALSE(f.gate.next(0, f.end, N).has_value());
}

TEST(SpectrumFrameGate, WindowStartsAtTheFirstSampleAfterTheCrossing) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  const auto window = f.gate.next(0, f.end, N);
  ASSERT_TRUE(window.has_value());
  EXPECT_TRUE(is_rise(window->first)) << window->first;
  EXPECT_LT(window->trigger_position, static_cast<double>(window->first));
  EXPECT_GT(window->trigger_position, static_cast<double>(window->first - 1));
  EXPECT_EQ(window->end, window->first + static_cast<std::int64_t>(N));
  EXPECT_GE(window->first, WARM_UP);
}

TEST(SpectrumFrameGate, NormalTakesTheNewestCompleteWindow) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  const auto window = f.gate.next(0, f.end, N);
  ASSERT_TRUE(window.has_value());
  EXPECT_LE(window->end, f.end);
  // No later rising edge leaves room for a whole window.
  for (auto n = window->first + 1; n + static_cast<std::int64_t>(N) <= f.end;
       ++n) {
    EXPECT_FALSE(is_rise(n)) << n;
  }
}

TEST(SpectrumFrameGate, NormalNeverRepeatsAnEvent) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  const auto first = f.gate.next(0, f.end, N);
  ASSERT_TRUE(first.has_value());
  EXPECT_FALSE(f.gate.next(0, f.end, N).has_value()) << "same signal";
  f.feed(2 * HALF);
  const auto second = f.gate.next(0, f.end, N);
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(second->first, first->first + static_cast<std::int64_t>(2 * HALF));
}

TEST(SpectrumFrameGate, WaitsUntilTheWholeWindowIsAvailable) {
  fixture f(spectrum_trigger_mode::normal);
  // The first edge after the arming is at WARM_UP + HALF.
  const std::int64_t rise = WARM_UP + static_cast<std::int64_t>(HALF);
  f.feed(2 * HALF);
  const auto complete = rise + static_cast<std::int64_t>(N);
  EXPECT_FALSE(f.gate.next(0, complete - 1, N).has_value());
  const auto window = f.gate.next(0, complete, N);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, rise);
}

TEST(SpectrumFrameGate, SkipsWindowsThatLeftTheHistory) {
  fixture f(spectrum_trigger_mode::single);
  f.feed(200);
  // The first edge after the arming is no longer in the history.
  const std::int64_t rise = WARM_UP + static_cast<std::int64_t>(HALF);
  const auto window = f.gate.next(rise + 1, f.end, N);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, rise + static_cast<std::int64_t>(2 * HALF));
}

TEST(SpectrumFrameGate, SingleRetainsTheFirstWindowUntilRearm) {
  fixture f(spectrum_trigger_mode::single);
  f.feed(200);
  const auto window = f.gate.next(0, f.end, N);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, WARM_UP + static_cast<std::int64_t>(HALF));
  EXPECT_TRUE(f.gate.held());
  f.feed(200);
  EXPECT_FALSE(f.gate.next(0, f.end, N).has_value()) << "retained";

  const auto armed = f.end;
  f.gate.rearm(armed);
  EXPECT_FALSE(f.gate.held());
  f.feed(200);
  const auto next = f.gate.next(0, f.end, N);
  ASSERT_TRUE(next.has_value());
  EXPECT_GE(next->trigger_position, static_cast<double>(armed));
  EXPECT_LT(next->first, armed + static_cast<std::int64_t>(2 * HALF + 1));
}

TEST(SpectrumFrameGate, RearmDoesNotAffectNormalMode) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  f.gate.rearm(f.end);
  EXPECT_TRUE(f.gate.next(0, f.end, N).has_value());
}

TEST(SpectrumFrameGate, WatchesTheConfiguredChannel) {
  // B stays low in fixture::feed(), so a trigger on B never fires.
  fixture f(spectrum_trigger_mode::normal, rising(channel::b));
  f.feed(200);
  EXPECT_FALSE(f.gate.next(0, f.end, N).has_value());
}

TEST(SpectrumFrameGate, ModeChangeDiscardsPendingEvents) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  f.gate.configure(spectrum_trigger_mode::single, rising(), f.end);
  EXPECT_FALSE(f.gate.next(0, f.end, N).has_value());
  f.feed(2 * HALF + N);
  EXPECT_TRUE(f.gate.next(0, f.end, N).has_value());
}

TEST(SpectrumFrameGate, SameSettingsKeepPendingEvents) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  // A view or quantity change repeats the same trigger settings.
  f.gate.configure(spectrum_trigger_mode::normal, rising(), f.end);
  EXPECT_TRUE(f.gate.next(0, f.end, N).has_value());
}

TEST(SpectrumFrameGate, ConditionChangeDiscardsPendingEvents) {
  fixture f(spectrum_trigger_mode::normal);
  f.feed(200);
  f.gate.configure(spectrum_trigger_mode::normal, rising(channel::a, 0.5F),
                   f.end);
  EXPECT_FALSE(f.gate.next(0, f.end, N).has_value());
}

}  // namespace
