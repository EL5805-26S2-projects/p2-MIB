/* Pruebas de aceptación del disparador del analizador de espectro por su
 * interfaz: los modos inactivo, normal y único, rearm(), las fuentes A y B,
 * las dos pendientes, el modo respuesta y la independencia del troceo y de
 * F_s.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): comprobar que el analizador entrega cuadros
 * disparados solo cuando hay un cruce y que la ruta inactiva no cambia.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "instruments/mib_spectrum_analyzer.h"
#include "instruments/spectrum_analyzer.h"
#include "spectrum_test_support.h"

namespace {

using instruments::channel;
using instruments::mib_spectrum_analyzer;
using instruments::slope;
using instruments::spectrum_frame;
using instruments::spectrum_quantity;
using instruments::spectrum_trigger_mode;
using instruments::trigger_condition;

using spectrum_test::make;
using spectrum_test::timing_of;

instruments::spectrum_settings triggered_view(
    spectrum_trigger_mode mode, channel source = channel::a, float level = 0.0F,
    slope edge = slope::rising,
    spectrum_quantity quantity = spectrum_quantity::input) {
  auto s = spectrum_test::view(101, 0.0, 20000.0,
                               instruments::frequency_axis::linear, quantity);
  s.trigger_mode = mode;
  s.trigger = trigger_condition{source, level, edge};
  return s;
}

mib_spectrum_analyzer* as_mib(instruments::spectrum_analyzer& analyzer) {
  return dynamic_cast<mib_spectrum_analyzer*>(&analyzer);
}

void append(std::vector<float>& dst, std::size_t count, float value) {
  dst.insert(dst.end(), count, value);
}

/// Plateaus of @p low_value followed by one of @p high_value.  The returned
/// indices are the first sample of each high plateau, i.e. the sample after
/// a rising crossing through level 0.
struct pulse_train {
  std::vector<float> samples;
  std::vector<std::size_t> rises;
};

pulse_train make_pulses(std::size_t periods, std::size_t low, std::size_t high,
                        float low_value = -0.5F, float high_value = 0.5F) {
  pulse_train p;
  for (std::size_t k = 0; k < periods; ++k) {
    append(p.samples, low, low_value);
    p.rises.push_back(p.samples.size());
    append(p.samples, high, high_value);
  }
  return p;
}

TEST(SpectrumTriggerAnalysis, OffModeKeepsTheUntriggeredFrames) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::off);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  const auto p = make_pulses(1, 200, n + 200);
  analyzer->push(p.samples, p.samples);
  spectrum_frame frame;
  std::size_t frames = 0;
  while (analyzer->render(frame)) {
    EXPECT_FALSE(frame.triggered);
    ++frames;
  }
  EXPECT_GE(frames, 1U);
  EXPECT_FALSE(mib->trigger_position().has_value());
}

TEST(SpectrumTriggerAnalysis, NormalModeWaitsForACrossing) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  // A constant above the level never arms the detector.
  std::vector<float> above(2 * n, 0.5F);
  analyzer->push(above, above);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame));

  // Go below the level, then cross it with enough samples for one window.
  std::vector<float> low;
  append(low, 200, -0.5F);
  const std::size_t rise = above.size() + low.size();
  analyzer->push(low, low);
  EXPECT_FALSE(analyzer->render(frame)) << "no crossing yet";

  std::vector<float> high;
  append(high, n + 200, 0.5F);
  analyzer->push(high, high);
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  EXPECT_EQ(frame.points.size(), s.width);
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(rise));
}

TEST(SpectrumTriggerAnalysis, NormalModeWaitsForTheWholeWindow) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  std::vector<float> x;
  append(x, 200, -0.5F);
  const std::size_t rise = x.size();
  append(x, n - 1, 0.5F);
  analyzer->push(x, x);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame)) << "window still incomplete";
  EXPECT_FALSE(mib->trigger_position().has_value());

  const std::vector<float> last(1, 0.5F);
  analyzer->push(last, last);
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(rise));
}

TEST(SpectrumTriggerAnalysis, NormalModeDeliversOneFramePerCrossing) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  const auto p = make_pulses(3, 200, n + 200);
  analyzer->push(p.samples, p.samples);
  spectrum_frame frame;
  for (std::size_t k = 0; k < p.rises.size(); ++k) {
    ASSERT_TRUE(analyzer->render(frame)) << "crossing " << k;
    EXPECT_TRUE(frame.triggered);
    const auto position = mib->trigger_position();
    ASSERT_TRUE(position.has_value());
    EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(p.rises[k]));
  }
  EXPECT_FALSE(analyzer->render(frame));
}

TEST(SpectrumTriggerAnalysis, SingleModeHoldsTheFirstFrameUntilRearm) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::single);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  std::size_t pushed = 0;
  const auto push_pulse = [&](std::size_t high_length) {
    std::vector<float> chunk;
    append(chunk, 200, -0.5F);
    const std::size_t rise = pushed + chunk.size();
    append(chunk, high_length, 0.5F);
    analyzer->push(chunk, chunk);
    pushed += chunk.size();
    return rise;
  };

  spectrum_frame frame;
  const std::size_t rise1 = push_pulse(n + 200);
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(rise1));

  const std::size_t rise2 = push_pulse(n + 200);
  EXPECT_FALSE(analyzer->render(frame)) << "retained after the second";
  const std::size_t rise3 = push_pulse(n + 200);
  EXPECT_FALSE(analyzer->render(frame)) << "retained after the third";

  analyzer->rearm();
  const std::size_t rise4 = push_pulse(n + 200);
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(rise4));
  EXPECT_GT(rise4, rise2);
  EXPECT_GT(rise3, rise2);
}

TEST(SpectrumTriggerAnalysis, TriggerCanWatchChannelB) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal, channel::b, 0.0F,
                                slope::rising, spectrum_quantity::both);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  const auto p = make_pulses(2, 200, n + 200);
  // A stays above the level, so only B can trigger.
  const std::vector<float> a(p.samples.size(), 0.4F);
  analyzer->push(a, p.samples);
  spectrum_frame frame;
  for (std::size_t k = 0; k < p.rises.size(); ++k) {
    ASSERT_TRUE(analyzer->render(frame)) << "crossing " << k;
    EXPECT_TRUE(frame.triggered);
    EXPECT_EQ(frame.points.size(), s.width);
    EXPECT_EQ(frame.output_points.size(), s.width);
    const auto position = mib->trigger_position();
    ASSERT_TRUE(position.has_value());
    EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(p.rises[k]));
  }
}

TEST(SpectrumTriggerAnalysis, FallingSlopeTriggers) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal, channel::a, 0.0F,
                                slope::falling);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  std::vector<float> x;
  append(x, n + 200, 0.5F);
  const std::size_t fall = x.size();
  append(x, n + 200, -0.5F);
  analyzer->push(x, x);
  spectrum_frame frame;
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(fall));
}

TEST(SpectrumTriggerAnalysis, ChangingTheSourceDiscardsPendingEvents) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  // A crossing in A, not handed over yet.
  const auto p = make_pulses(1, 200, n + 200);
  analyzer->push(p.samples, p.samples);

  auto other = s;
  other.trigger.source = channel::b;
  analyzer->configure(other);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame)) << "the old A event is discarded";

  const std::size_t pushed = p.samples.size();
  std::vector<float> b;
  append(b, 200, -0.5F);
  const std::size_t rise = pushed + b.size();
  append(b, n + 200, 0.5F);
  const std::vector<float> a(b.size(), 0.4F);
  analyzer->push(a, b);
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(rise));
}

TEST(SpectrumTriggerAnalysis, TriggerIsIndependentOfTheChunking) {
  for (const double fs : {44100.0, 48000.0}) {
    SCOPED_TRACE(testing::Message() << "F_s = " << fs);
    const auto s = triggered_view(spectrum_trigger_mode::normal);
    const std::size_t n = timing_of(s, fs).window_length;
    const auto p = make_pulses(1, 200, n + 200);
    std::optional<double> positions[2];
    for (int run = 0; run < 2; ++run) {
      auto analyzer = make(fs, s);
      auto* mib = as_mib(*analyzer);
      ASSERT_NE(mib, nullptr);
      const std::size_t chunk = run == 0 ? 1 : 4096;
      for (std::size_t i = 0; i < p.samples.size(); i += chunk) {
        const std::size_t count = std::min(chunk, p.samples.size() - i);
        const auto part = std::span<const float>(p.samples).subspan(i, count);
        analyzer->push(part, part);
      }
      spectrum_frame frame;
      ASSERT_TRUE(analyzer->render(frame));
      EXPECT_TRUE(frame.triggered);
      positions[run] = mib->trigger_position();
      ASSERT_TRUE(positions[run].has_value());
      EXPECT_EQ(std::floor(*positions[run]) + 1.0,
                static_cast<double>(p.rises.front()));
    }
    ASSERT_TRUE(positions[0].has_value());
    ASSERT_TRUE(positions[1].has_value());
    EXPECT_DOUBLE_EQ(*positions[0], *positions[1]);
  }
}

TEST(SpectrumTriggerAnalysis, ResponseStillGivesNoFrameWithTrigger) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal, channel::a, 0.0F,
                                slope::rising, spectrum_quantity::response);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  const auto p = make_pulses(1, 200, n + 200);
  analyzer->push(p.samples, p.samples);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame));
}

}  // namespace
