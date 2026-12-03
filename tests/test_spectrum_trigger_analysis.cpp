/* Pruebas de aceptación del disparador del analizador de espectro por su
 * interfaz: los modos inactivo, normal y único, rearm(), las fuentes A y B,
 * las dos pendientes, el modo respuesta y la independencia del troceo y de
 * F_s.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): comprobar que el analizador entrega cuadros
 * disparados solo cuando hay un cruce y que la ruta inactiva no cambia.
 *
 * Modificación: calentamiento del disparo adaptativo, cuadro más reciente
 * en modo normal, retraso acotado y robustez al ruido.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: Los eventos vienen ahora de scope_trigger, que no informa
 * cruces durante su primera ventana; y dos pruebas nuevas cubren las
 * fallas de la primera versión (cuadros atrasados hasta la longitud del
 * historial y disparos en la pendiente contraria con ruido).
 *
 * Modificación: H también da cuadros disparados.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03): la prueba que esperaba que H no diera cuadros
 * pasa a verificar que su ventana empieza después del cruce.
 *
 * Modificación: señal suficiente para una ventana de H en un múltiplo del
 * avance.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #36 (M3-06): con disparo, H promedia las ventanas posteriores
 * al cruce, que terminan en múltiplos del avance.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <random>
#include <span>
#include <vector>

#include "instruments/mib_spectrum_analyzer.h"
#include "instruments/scope_trigger.h"
#include "instruments/spectrum_analyzer.h"
#include "instruments/spectrum_analyzer_policy.h"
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

/// Samples after a prepare() or a change of source during which the
/// adaptive trigger reports no crossing (scope_trigger::WINDOW_SECONDS).
std::size_t warm_up(double fs) {
  return static_cast<std::size_t>(
             std::ceil(instruments::scope_trigger::WINDOW_SECONDS * fs)) +
         1;
}

/// Plateaus of @p low_value followed by one of @p high_value.  The returned
/// indices are the first sample of each high plateau, i.e. the sample after
/// a rising crossing through level 0.
struct pulse_train {
  std::vector<float> samples;
  std::vector<std::size_t> rises;
};

/// A warm-up of @p low_value comes first, so every rise is reported.
pulse_train make_pulses(double fs, std::size_t periods, std::size_t low,
                        std::size_t high, float low_value = -0.5F,
                        float high_value = 0.5F) {
  pulse_train p;
  append(p.samples, warm_up(fs), low_value);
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

  const auto p = make_pulses(fs, 1, 200, n + 200);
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
  append(x, warm_up(fs) + 200, -0.5F);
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

TEST(SpectrumTriggerAnalysis, NormalModeShowsEachNewCrossing) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  // Rendered after each pulse: one frame per crossing, never repeated.
  const auto p = make_pulses(fs, 3, 200, n + 200);
  const std::size_t period = 200 + n + 200;
  spectrum_frame frame;
  std::size_t pushed = 0;
  for (std::size_t k = 0; k < p.rises.size(); ++k) {
    const std::size_t count = (k == 0 ? warm_up(fs) : 0) + period;
    analyzer->push(std::span<const float>(p.samples).subspan(pushed, count),
                   std::span<const float>(p.samples).subspan(pushed, count));
    pushed += count;
    ASSERT_TRUE(analyzer->render(frame)) << "crossing " << k;
    EXPECT_TRUE(frame.triggered);
    const auto position = mib->trigger_position();
    ASSERT_TRUE(position.has_value());
    EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(p.rises[k]));
    EXPECT_FALSE(analyzer->render(frame)) << "repeated crossing " << k;
  }
}

TEST(SpectrumTriggerAnalysis, NormalModeSkipsToTheNewestCrossing) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  // Three crossings arrive before render(): only the newest is shown.
  const auto p = make_pulses(fs, 3, 200, n + 200);
  analyzer->push(p.samples, p.samples);
  spectrum_frame frame;
  ASSERT_TRUE(analyzer->render(frame));
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(p.rises.back()));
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
    append(chunk, pushed == 0 ? warm_up(fs) + 200 : 200, -0.5F);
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

  const auto p = make_pulses(fs, 2, 200, n + 200);
  // A stays above the level, so only B can trigger.
  const std::vector<float> a(p.samples.size(), 0.4F);
  analyzer->push(a, p.samples);
  spectrum_frame frame;
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  EXPECT_EQ(frame.points.size(), s.width);
  EXPECT_EQ(frame.output_points.size(), s.width);
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(p.rises.back()));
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
  append(x, warm_up(fs) + n + 200, 0.5F);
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
  const auto p = make_pulses(fs, 1, 200, n + 200);
  analyzer->push(p.samples, p.samples);

  auto other = s;
  other.trigger.source = channel::b;
  analyzer->configure(other);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame)) << "the old A event is discarded";

  const std::size_t pushed = p.samples.size();
  // A new source restarts the trigger, which warms up again.
  std::vector<float> b;
  append(b, warm_up(fs) + 200, -0.5F);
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
    const auto p = make_pulses(fs, 1, 200, n + 200);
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

// The response H also uses the trigger (FR-15): its windows start after
// the crossing.  They are longer than those of X and Y and end at multiples
// of the hop, so the signal must last the window plus one hop after it.
TEST(SpectrumTriggerAnalysis, ResponseFramesStartAfterTheCrossing) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal, channel::a, 0.0F,
                                slope::rising, spectrum_quantity::response);
  const auto timing =
      instruments::spectrum_analyzer_policy::response_timing_for(
          spectrum_test::grid_of(s, fs));
  const std::size_t n = timing.window_length + timing.hop_length;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);
  const auto p = make_pulses(fs, 1, 200, n + 200);
  analyzer->push(p.samples, p.samples);
  spectrum_frame frame;
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_TRUE(frame.triggered);
  EXPECT_TRUE(frame.phase_valid);
  const auto position = mib->trigger_position();
  ASSERT_TRUE(position.has_value());
  EXPECT_EQ(std::floor(*position) + 1.0, static_cast<double>(p.rises.front()));
}

/// Distance, in periods, from @p position to the nearest rising zero
/// crossing of sin(2 pi f n / fs).
double cycles_from_rising_zero(double position, double f, double fs) {
  const double cycles = position * f / fs;
  return std::abs(cycles - std::round(cycles));
}

/// sin(2 pi f n / fs) of amplitude 0.5, plus white Gaussian noise for the
/// given SNR, from sample @p first on.
std::vector<float> noisy_sine(double f, double fs, double snr_db,
                              std::size_t first, std::size_t count,
                              std::mt19937& rng) {
  const double amplitude = 0.5;
  const double sigma =
      amplitude / std::sqrt(2.0) * std::pow(10.0, -snr_db / 20.0);
  std::normal_distribution<double> noise(0.0, sigma);
  std::vector<float> x(count);
  for (std::size_t i = 0; i < count; ++i) {
    const auto n = static_cast<double>(first + i);
    x[i] = static_cast<float>(
        amplitude * std::sin(2.0 * std::numbers::pi * f * n / fs) + noise(rng));
  }
  return x;
}

// The first version served the oldest pending crossing, so with a 1 kHz
// tone the frames fell behind by the whole history (2.7 s at 48 kHz).
TEST(SpectrumTriggerAnalysis, NormalModeFramesFollowTheSignal) {
  const double fs = 48000.0;
  const auto s = triggered_view(spectrum_trigger_mode::normal);
  const std::size_t n = timing_of(s, fs).window_length;
  const std::size_t block = 512;
  auto analyzer = make(fs, s);
  auto* mib = as_mib(*analyzer);
  ASSERT_NE(mib, nullptr);

  // The newest complete window ends within one block of the newest sample;
  // the trigger stores events 5 ms apart at most.
  const double bound = static_cast<double>(n + block) +
                       instruments::scope_trigger::EVENT_SPACING_SECONDS * fs +
                       1.0;
  std::mt19937 rng(7);
  spectrum_frame frame;
  std::size_t pushed = 0;
  std::size_t frames = 0;
  while (pushed < static_cast<std::size_t>(10.0 * fs)) {
    const auto x = noisy_sine(1000.0, fs, 60.0, pushed, block, rng);
    analyzer->push(x, x);
    pushed += block;
    if (analyzer->render(frame)) {
      ++frames;
      const double lag = static_cast<double>(pushed) - *mib->trigger_position();
      ASSERT_LE(lag, bound) << "at sample " << pushed;
    }
  }
  EXPECT_GT(frames, 100U);
}

// NFR-7 for the analyzer's trigger: with SNR 20 dB, every frame is
// triggered within 10 % of a period of a rising crossing of the clean
// signal (the first version, without hysteresis, also fired on the falling
// edge, i.e. half a period off).
TEST(SpectrumTriggerAnalysis, NoiseDoesNotTriggerOnTheOppositeSlope) {
  const double fs = 48000.0;
  for (const double f : {100.0, 1000.0}) {
    SCOPED_TRACE(testing::Message() << "f = " << f << " Hz");
    const auto s = triggered_view(spectrum_trigger_mode::normal);
    auto analyzer = make(fs, s);
    auto* mib = as_mib(*analyzer);
    ASSERT_NE(mib, nullptr);
    std::mt19937 rng(11);
    spectrum_frame frame;
    std::size_t pushed = 0;
    std::size_t frames = 0;
    while (pushed < static_cast<std::size_t>(3.0 * fs)) {
      const auto x = noisy_sine(f, fs, 20.0, pushed, 256, rng);
      analyzer->push(x, x);
      pushed += x.size();
      while (analyzer->render(frame)) {
        ++frames;
        EXPECT_LT(cycles_from_rising_zero(*mib->trigger_position(), f, fs), 0.1)
            << "trigger at " << *mib->trigger_position();
      }
    }
    EXPECT_GT(frames, 50U);
  }
}

}  // namespace
