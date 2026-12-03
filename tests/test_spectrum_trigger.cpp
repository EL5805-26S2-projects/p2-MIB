/* Pruebas del adaptador del disparador del analizador y de la compuerta de
 * cuadros: cruces con posición absoluta, canal y pendiente, armado, cola de
 * eventos, modos inactivo, normal y único, y rearmado.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): verificar por separado el detector y la máquina
 * de estados que el analizador compone para disparar sus cuadros.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "instruments/spectrum_frame_gate.h"
#include "instruments/spectrum_trigger.h"

namespace {

using instruments::channel;
using instruments::slope;
using instruments::spectrum_frame_gate;
using instruments::spectrum_trigger;
using instruments::spectrum_trigger_mode;
using instruments::trigger_condition;

trigger_condition rising(float level = 0.0F, channel source = channel::a) {
  return trigger_condition{source, level, slope::rising};
}

trigger_condition falling(float level = 0.0F, channel source = channel::a) {
  return trigger_condition{source, level, slope::falling};
}

void feed(spectrum_trigger& trigger, const std::vector<float>& x,
          std::int64_t first = 0) {
  trigger.process(std::span<const float>(x), first);
}

void feed(spectrum_trigger& trigger, const std::vector<float>& a,
          const std::vector<float>& b, std::int64_t first = 0) {
  trigger.process(std::span<const float>(a), std::span<const float>(b), first);
}

void feed(spectrum_frame_gate& gate, const std::vector<float>& a,
          const std::vector<float>& b, std::int64_t first = 0) {
  gate.process(std::span<const float>(a), std::span<const float>(b), first);
}

void feed_a(spectrum_frame_gate& gate, const std::vector<float>& a,
            std::int64_t first = 0) {
  static const std::vector<float> empty;
  feed(gate, a, empty, first);
}

// A crossing from -1 to +1 through level 0 lies at position 1.5: between
// samples 1 and 2, halfway.  The first sample after it is 2.
TEST(SpectrumTrigger, RisingCrossingHasItsAbsolutePosition) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, -1.0F, 1.0F, 1.0F});
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 1.5);
  trigger.pop();
  EXPECT_TRUE(trigger.empty());
}

TEST(SpectrumTrigger, FallingCrossingHasItsAbsolutePosition) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(falling(), 0);
  feed(trigger, {1.0F, 1.0F, -1.0F, -1.0F});
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 1.5);
}

TEST(SpectrumTrigger, FindsCrossingsBetweenBlocks) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, -1.0F}, 0);
  EXPECT_TRUE(trigger.empty());
  feed(trigger, {1.0F, 1.0F}, 2);
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 1.5);
}

TEST(SpectrumTrigger, WatchesTheConfiguredChannel) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(0.0F, channel::b), 0);
  // Only A crosses: the configured source is B, so nothing is stored.
  feed(trigger, {-1.0F, -1.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 1.0F, 1.0F});
  EXPECT_TRUE(trigger.empty());
  // Now B crosses, with A flat.
  feed(trigger, {1.0F, 1.0F, 1.0F, 1.0F}, {-1.0F, -1.0F, 1.0F, 1.0F}, 4);
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 5.5);
}

TEST(SpectrumTrigger, IgnoresEventsBeforeArmedFrom) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  // Two crossings at 1.5 and 4.5; the first one is before arm_from.
  trigger.configure(rising(), 3);
  feed(trigger, {-1.0F, -1.0F, 1.0F, 1.0F, -1.0F, 1.0F});
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 4.5);
  trigger.pop();
  EXPECT_TRUE(trigger.empty());
}

TEST(SpectrumTrigger, RepeatedConditionKeepsPendingEvents) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, -1.0F, 1.0F, 1.0F});
  ASSERT_TRUE(trigger.oldest().has_value());
  // The same condition with another arm_from must not discard the event.
  trigger.configure(rising(), 100);
  EXPECT_TRUE(trigger.oldest().has_value());
}

TEST(SpectrumTrigger, ChangedConditionDiscardsPendingEvents) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, -1.0F, 1.0F, 1.0F});
  ASSERT_TRUE(trigger.oldest().has_value());
  trigger.configure(rising(0.5F), 0);
  EXPECT_TRUE(trigger.empty());
  // The new level is crossed at (0.5 + 0.2) / (0.7 + 0.2) = 7/9.
  feed(trigger, {-0.2F, 0.7F});
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_NEAR(*position, 7.0 / 9.0, 1e-6);
}

TEST(SpectrumTrigger, ResetRestartsTheDetector) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, -1.0F}, 0);  // armed, no crossing yet
  trigger.reset(0);
  // The previous sample is gone, so this block cannot complete a crossing.
  feed(trigger, {1.0F, 1.0F}, 2);
  EXPECT_TRUE(trigger.empty());
  // The next full crossing is found again.
  feed(trigger, {-1.0F, 1.0F}, 4);
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 4.5);
}

TEST(SpectrumTrigger, ArmFromKeepsTheDetectorArmed) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, -1.0F}, 0);  // armed, no crossing yet
  trigger.arm_from(1);
  feed(trigger, {1.0F}, 2);
  const auto position = trigger.oldest();
  ASSERT_TRUE(position.has_value());
  EXPECT_DOUBLE_EQ(*position, 1.5);
}

TEST(SpectrumTrigger, RingKeepsTheNewestEvents) {
  spectrum_trigger trigger;
  trigger.prepare(8);
  trigger.configure(rising(), 0);
  std::vector<float> x(20);
  for (std::size_t i = 0; i < x.size(); ++i) {
    x[i] = (i % 2 == 0) ? -1.0F : 1.0F;
  }
  feed(trigger, x);  // crossings at 0.5, 2.5, ..., 18.5
  std::vector<double> positions;
  while (const auto position = trigger.oldest()) {
    positions.push_back(*position);
    trigger.pop();
  }
  ASSERT_EQ(positions.size(), 8U);
  for (std::size_t k = 0; k < positions.size(); ++k) {
    EXPECT_DOUBLE_EQ(positions[k], 4.5 + 2.0 * static_cast<double>(k));
  }
}

TEST(SpectrumTrigger, PopAndClearRemoveEvents) {
  spectrum_trigger trigger;
  trigger.prepare(16);
  trigger.configure(rising(), 0);
  feed(trigger, {-1.0F, 1.0F});
  ASSERT_TRUE(trigger.oldest().has_value());
  trigger.pop();
  EXPECT_TRUE(trigger.empty());
  trigger.pop();  // empty is harmless
  EXPECT_TRUE(trigger.empty());
  feed(trigger, {-1.0F, 1.0F}, 2);
  ASSERT_TRUE(trigger.oldest().has_value());
  trigger.clear();
  EXPECT_TRUE(trigger.empty());
}

TEST(SpectrumFrameGate, OffProducesNoWindow) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::off, rising(), 0);
  feed_a(gate, {-1.0F, -1.0F, 1.0F, 1.0F});
  EXPECT_FALSE(gate.next(0, 4, 4).has_value());
}

TEST(SpectrumFrameGate, NormalWindowStartsAfterTheCrossing) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, -1.0F, 1.0F, 1.0F});  // crossing at 1.5
  const auto window = gate.next(0, 6, 4);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 2);
  EXPECT_EQ(window->end, 6);
  EXPECT_DOUBLE_EQ(window->trigger_position, 1.5);
  EXPECT_FALSE(gate.next(0, 6, 4).has_value());
}

TEST(SpectrumFrameGate, WaitsUntilTheWholeWindowIsAvailable) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, -1.0F, 1.0F, 1.0F});  // window [2, 6)
  EXPECT_FALSE(gate.next(0, 5, 4).has_value()) << "window not complete";
  const auto window = gate.next(0, 6, 4);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 2);
}

TEST(SpectrumFrameGate, DiscardsEventsWhoseWindowLeftTheHistory) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F, -1.0F, 1.0F});  // crossings at 0.5 and 2.5
  // The first window [1, 3) starts before the history: it is dropped.
  const auto window = gate.next(2, 10, 2);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 3);
  EXPECT_EQ(window->end, 5);
  EXPECT_DOUBLE_EQ(window->trigger_position, 2.5);
  EXPECT_FALSE(gate.next(0, 10, 2).has_value());
}

TEST(SpectrumFrameGate, NormalDeliversOneWindowPerEvent) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F, -1.0F, 1.0F});
  const auto first = gate.next(0, 5, 2);
  ASSERT_TRUE(first.has_value());
  EXPECT_EQ(first->first, 1);
  EXPECT_EQ(first->end, 3);
  const auto second = gate.next(0, 5, 2);
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(second->first, 3);
  EXPECT_EQ(second->end, 5);
  EXPECT_FALSE(gate.next(0, 5, 2).has_value());
}

TEST(SpectrumFrameGate, SingleRetainsTheFirstWindow) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::single, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F, -1.0F, 1.0F});
  const auto window = gate.next(0, 5, 2);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 1);
  EXPECT_TRUE(gate.held());
  EXPECT_FALSE(gate.next(0, 5, 2).has_value());
  // Events found while retained are discarded.
  feed_a(gate, {-1.0F, 1.0F}, 4);
  EXPECT_FALSE(gate.next(0, 7, 2).has_value());
}

TEST(SpectrumFrameGate, RearmAllowsTheNextWindow) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::single, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F});
  ASSERT_TRUE(gate.next(0, 3, 2).has_value());
  ASSERT_TRUE(gate.held());
  gate.rearm(2);
  feed_a(gate, {-1.0F, 1.0F}, 2);  // crossing at 2.5
  const auto window = gate.next(0, 5, 2);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 3);
  EXPECT_EQ(window->end, 5);
  EXPECT_DOUBLE_EQ(window->trigger_position, 2.5);
}

TEST(SpectrumFrameGate, ModeChangeDiscardsPendingEvents) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F});  // crossing at 0.5, not handed over yet
  gate.configure(spectrum_trigger_mode::single, rising(), 2);
  EXPECT_FALSE(gate.next(0, 10, 2).has_value());
  // A new crossing after the change is used.
  feed_a(gate, {-1.0F, 1.0F}, 2);  // crossing at 2.5
  const auto window = gate.next(0, 5, 2);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 3);
}

TEST(SpectrumFrameGate, SameSettingsKeepPendingEvents) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F});  // crossing at 0.5
  // A view or quantity change repeats the same trigger settings.
  gate.configure(spectrum_trigger_mode::normal, rising(), 100);
  const auto window = gate.next(0, 3, 2);
  ASSERT_TRUE(window.has_value());
  EXPECT_EQ(window->first, 1);
}

TEST(SpectrumFrameGate, ConditionChangeDiscardsPendingEvents) {
  spectrum_frame_gate gate;
  gate.prepare(16);
  gate.configure(spectrum_trigger_mode::normal, rising(), 0);
  feed_a(gate, {-1.0F, 1.0F});  // crossing at 0.5
  gate.configure(spectrum_trigger_mode::normal, rising(0.5F), 0);
  EXPECT_FALSE(gate.next(0, 10, 2).has_value());
}

}  // namespace
