/* Pruebas del osciloscopio del grupo a través de la factory, como lo usa
 * el arnés de evaluación.  Crecen con cada issue del milestone M1.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar el historial de A y B (M1-01): los últimos 10 s se
 * recuperan con cualquier Fs, alineados, y en modo detenido no cambian.
 *
 * Modificación: pruebas de los modos de disparo y del armado del cuadro.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar M1-03: inactivo, automático, normal y único, la
 * posición del disparo, el canal fuente y NFR-16.
 *
 * Modificación: prueba de estabilidad del disparo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar NFR-6 en 100 cuadros consecutivos (M1-02).
 *
 * Modificación: pruebas de exploración del historial.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar FR-6 y FR-7: detenido se redibuja con escalas
 * nuevas y se recorren los últimos 10 s (M1-03).
 *
 * Modificación: prueba de la autoescala a través de la interfaz.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que autoscale() propone sin aplicar y que la
 * propuesta cumple NFR-8 (M1-06).
 *
 * Modificación: pruebas de aceptación de NFR-4, NFR-5, NFR-7 y NFR-8.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar cada requisito no funcional del osciloscopio por
 * la interfaz, como el arnés de evaluación, con varias Fs, P y escalas
 * (M1-09).
 *
 * Modificación: prueba de la producción de cuadros (NFR-16).
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar un cuadro cada 50 ms de señal o menos en los
 * modos inactivo y automático con varios tamaños de bloque (M1-09).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <stdexcept>
#include <vector>

#include "instruments/factory.h"
#include "instruments/mib_oscilloscope.h"
#include "instruments/scope_scales.h"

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

// ---------------------------------------------------------------------------
// Trigger modes and frames (M1-03)
// ---------------------------------------------------------------------------

namespace {

using instruments::scope_frame;
using instruments::scope_settings;
using instruments::scope_trigger_mode;

/// Pushes @p seconds of a{n} = fa(n) and b{n} = fb(n) in blocks of 512,
/// starting at absolute index @p first, rendering after every block like
/// the instrument thread.  Returns how many renders gave a frame, and
/// leaves the last one in @p frame.
template <typename FA, typename FB>
int run(instruments::oscilloscope& scope, double fs, double seconds,
        index_type first, FA fa, FB fb, scope_frame& frame) {
  const auto total = static_cast<std::size_t>(seconds * fs);
  std::vector<float> a;
  std::vector<float> b;
  int frames = 0;
  for (std::size_t done = 0; done < total;) {
    const std::size_t n = std::min<std::size_t>(512, total - done);
    a.resize(n);
    b.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      const auto k = static_cast<double>(first) + static_cast<double>(done + i);
      a[i] = fa(k);
      b[i] = fb(k);
    }
    scope.push(a, b);
    frames += scope.render(frame) ? 1 : 0;
    done += n;
  }
  return frames;
}

/// 0.5 sin(2 pi f n / fs) as a sample generator.
auto sine_of(double f, double fs) {
  return [f, fs](double n) {
    return static_cast<float>(0.5 *
                              std::sin(2.0 * std::numbers::pi * f * n / fs));
  };
}

/// A constant signal (never crosses a level away from it).
auto constant(float v) {
  return [v](double) { return v; };
}

/// Value of a trace at time @p t, by linear interpolation between the two
/// vertices around it (the trace is dense near t in these tests).
float value_at(const std::vector<instruments::trace_vertex>& trace, double t) {
  for (std::size_t k = 1; k < trace.size(); ++k) {
    if (trace[k - 1].time <= t && t <= trace[k].time) {
      const double span = trace[k].time - trace[k - 1].time;
      const double w = span > 0.0 ? (t - trace[k - 1].time) / span : 0.0;
      return static_cast<float>(trace[k - 1].value +
                                w * (trace[k].value - trace[k - 1].value));
    }
  }
  return std::nanf("");
}

/// Settings for the mode tests: 1 ms/div, given mode, rising at 0.2 on A.
scope_settings mode_settings(scope_trigger_mode mode) {
  scope_settings s;
  s.seconds_per_division = 1e-3;
  s.trigger_mode = mode;
  s.trigger.level = 0.2f;
  return s;
}

}  // namespace

// Before any signal render() gives nothing and leaves the frame untouched.
TEST(OscilloscopeModesTest, NoSignalNoFrame) {
  scope_under_test t;
  t.scope->prepare(48000.0);
  scope_frame frame;
  frame.triggered = true;  // marker
  EXPECT_FALSE(t.scope->render(frame));
  EXPECT_TRUE(frame.triggered);
}

// Off: a free-run frame after every push, never triggered, with both
// traces; nothing new without a new push (NFR-16).
TEST(OscilloscopeModesTest, OffGivesAFrameAfterEveryPush) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  t.scope->configure(mode_settings(scope_trigger_mode::off));
  scope_frame frame;
  const int frames =
      run(*t.scope, fs, 0.2, 0, sine_of(1000, fs), constant(0.0f), frame);
  EXPECT_EQ(frames, static_cast<int>(0.2 * fs) / 512 + 1);
  EXPECT_FALSE(frame.triggered);
  EXPECT_FALSE(frame.traces[0].empty());
  EXPECT_FALSE(frame.traces[1].empty());
  EXPECT_FALSE(t.scope->render(frame));
}

// A hidden channel gets an empty trace.
TEST(OscilloscopeModesTest, HiddenChannelHasAnEmptyTrace) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::off);
  s.visible[1] = false;
  t.scope->configure(s);
  scope_frame frame;
  run(*t.scope, fs, 0.05, 0, sine_of(1000, fs), constant(0.1f), frame);
  EXPECT_FALSE(frame.traces[0].empty());
  EXPECT_TRUE(frame.traces[1].empty());
}

// Normal: frames are triggered and the trace crosses the level, rising, at
// time 0 (the trigger instant).
TEST(OscilloscopeModesTest, NormalFramesCrossTheLevelAtTimeZero) {
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    scope_under_test t;
    t.scope->prepare(fs);
    t.scope->configure(mode_settings(scope_trigger_mode::normal));
    scope_frame frame;
    const int frames =
        run(*t.scope, fs, 0.3, 0, sine_of(1000, fs), constant(0.0f), frame);
    ASSERT_GT(frames, 0) << "fs = " << fs;
    EXPECT_TRUE(frame.triggered);
    const auto& a = frame.traces[0];
    EXPECT_NEAR(value_at(a, 0.0), 0.2f, 0.01f) << "fs = " << fs;
    EXPECT_GT(value_at(a, 20e-6), value_at(a, -20e-6));  // rising
  }
}

// Normal without events gives no frame; after events stop, the last frame
// stays (render() keeps returning false).  Events found just before the
// signal stopped may still complete their frames during the next few
// milliseconds, so the check uses the signal after those.
TEST(OscilloscopeModesTest, NormalKeepsTheLastFrameWithoutEvents) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  t.scope->configure(mode_settings(scope_trigger_mode::normal));
  scope_frame frame;
  EXPECT_EQ(run(*t.scope, fs, 0.1, 0, constant(0.0f), constant(0.0f), frame),
            0);
  EXPECT_GT(
      run(*t.scope, fs, 0.2, 4800, sine_of(500, fs), constant(0.0f), frame), 0);
  run(*t.scope, fs, 0.1, 14400, constant(0.0f), constant(0.0f), frame);
  EXPECT_EQ(
      run(*t.scope, fs, 0.3, 19200, constant(0.0f), constant(0.0f), frame), 0);
}

// Automatic without events free-runs: untriggered frames, and never more
// than 50 ms of signal between two of them (NFR-16).
TEST(OscilloscopeModesTest, AutomaticFreeRunsWithoutEvents) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  t.scope->configure(mode_settings(scope_trigger_mode::automatic));
  const std::vector<float> block(512, 0.0f);
  scope_frame frame;
  std::size_t since_last = 0;
  std::size_t longest = 0;
  int frames = 0;
  for (int k = 0; k < 94; ++k) {  // about 1 s
    t.scope->push(block, block);
    since_last += block.size();
    if (t.scope->render(frame)) {
      ++frames;
      longest = std::max(longest, since_last);
      since_last = 0;
    }
  }
  EXPECT_GE(frames, 20);
  EXPECT_LE(static_cast<double>(longest), 0.05 * fs);
  EXPECT_FALSE(frame.triggered);
}

// Automatic with events synchronizes: the frames are triggered.
TEST(OscilloscopeModesTest, AutomaticSynchronizesWithEvents) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  t.scope->configure(mode_settings(scope_trigger_mode::automatic));
  scope_frame frame;
  const int frames =
      run(*t.scope, fs, 0.5, 0, sine_of(200, fs), constant(0.0f), frame);
  EXPECT_GE(frames, 10);
  EXPECT_TRUE(frame.triggered);
  EXPECT_NEAR(value_at(frame.traces[0], 0.0), 0.2f, 0.01f);
}

// Single: the first triggered frame stays until rearm(); then a new event
// gives a new frame.
TEST(OscilloscopeModesTest, SingleKeepsTheFirstFrameUntilRearm) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  t.scope->configure(mode_settings(scope_trigger_mode::single));
  scope_frame frame;
  EXPECT_EQ(run(*t.scope, fs, 0.5, 0, sine_of(300, fs), constant(0.0f), frame),
            1);
  EXPECT_TRUE(frame.triggered);
  EXPECT_EQ(
      run(*t.scope, fs, 0.5, 24000, sine_of(300, fs), constant(0.0f), frame),
      0);
  t.scope->rearm();
  EXPECT_EQ(
      run(*t.scope, fs, 0.5, 48000, sine_of(300, fs), constant(0.0f), frame),
      1);
}

// The trigger can watch channel B.
TEST(OscilloscopeModesTest, TriggersOnChannelB) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::normal);
  s.trigger.source = channel::b;
  t.scope->configure(s);
  scope_frame frame;
  const int frames =
      run(*t.scope, fs, 0.3, 0, constant(0.0f), sine_of(700, fs), frame);
  ASSERT_GT(frames, 0);
  EXPECT_NEAR(value_at(frame.traces[1], 0.0), 0.2f, 0.01f);
}

// The trigger position places the reference instant on screen: with 0.1 the
// screen spans from -1 ms to +9 ms at 1 ms/div.
TEST(OscilloscopeModesTest, TriggerPositionPlacesTheReference) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::normal);
  s.trigger_position = 0.1;
  t.scope->configure(s);
  scope_frame frame;
  ASSERT_GT(run(*t.scope, fs, 0.3, 0, sine_of(250, fs), constant(0.0f), frame),
            0);
  const auto& a = frame.traces[0];
  EXPECT_NEAR(a.front().time, -1e-3, 2e-5);
  EXPECT_NEAR(a.back().time, 9e-3, 2e-5);
}

// In normal mode, new settings redraw the last triggered frame around the
// same event, even without new events.
TEST(OscilloscopeModesTest, NewSettingsRedrawTheLastFrame) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::normal);
  t.scope->configure(s);
  scope_frame frame;
  ASSERT_GT(run(*t.scope, fs, 0.3, 0, sine_of(250, fs), constant(0.0f), frame),
            0);
  run(*t.scope, fs, 0.1, 14400, constant(0.0f), constant(0.0f), frame);
  s.seconds_per_division = 0.5e-3;  // narrower screen around the event
  t.scope->configure(s);
  ASSERT_TRUE(t.scope->render(frame));
  EXPECT_TRUE(frame.triggered);
  EXPECT_NEAR(frame.traces[0].front().time, -2.5e-3, 2e-5);
  EXPECT_NEAR(value_at(frame.traces[0], 0.0), 0.2f, 0.01f);
}

// ---------------------------------------------------------------------------
// Trigger stability (NFR-6)
// ---------------------------------------------------------------------------

namespace {

/// Time, nearest to 0, at which the trace crosses @p level with the given
/// slope, interpolating linearly between its vertices.
double crossing_near_zero(const std::vector<instruments::trace_vertex>& trace,
                          float level, instruments::slope edge) {
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t k = 1; k < trace.size(); ++k) {
    const double v0 = trace[k - 1].value - level;
    const double v1 = trace[k].value - level;
    const bool crosses = edge == instruments::slope::rising
                             ? (v0 < 0.0 && v1 >= 0.0)
                             : (v0 > 0.0 && v1 <= 0.0);
    if (!crosses) {
      continue;
    }
    const double t = trace[k - 1].time +
                     (trace[k].time - trace[k - 1].time) * v0 / (v0 - v1);
    if (std::fabs(t) < std::fabs(best)) {
      best = t;
    }
  }
  return best;
}

}  // namespace

// NFR-6: sines of 1 to 10 kHz, amplitude 0.1 to 1 FS, SNR 60 dB, level in
// the central half of the excursion, normal mode: in each of 100
// consecutive frames the trace crosses the level within 1 us of the
// trigger position (time 0).
TEST(OscilloscopeTriggerStabilityTest, HundredFramesWithinOneMicrosecond) {
  struct test_case {
    double fs, f, amplitude, level_ratio;
    instruments::slope edge;
  };
  const test_case cases[] = {
      {44100.0, 1000.0, 0.1, 0.0, instruments::slope::rising},
      {44100.0, 10000.0, 1.0, 0.5, instruments::slope::rising},
      {48000.0, 3300.0, 0.5, -0.5, instruments::slope::falling},
      {48000.0, 10000.0, 0.2, 0.4, instruments::slope::falling},
      {96000.0, 1000.0, 1.0, -0.4, instruments::slope::rising},
      {96000.0, 7000.0, 0.1, 0.5, instruments::slope::falling},
  };
  for (const auto& c : cases) {
    scope_under_test t;
    t.scope->prepare(c.fs);
    instruments::scope_settings s;
    s.seconds_per_division = 0.1e-3;  // 1 ms on screen: fewer samples than P
    s.visible = {true, false};
    s.trigger_mode = instruments::scope_trigger_mode::normal;
    s.trigger.level = static_cast<float>(c.level_ratio * c.amplitude);
    s.trigger.edge = c.edge;
    t.scope->configure(s);

    std::mt19937 rng(5);
    std::normal_distribution<double> noise(
        0.0, c.amplitude / (1000.0 * std::sqrt(2.0)));  // SNR 60 dB
    std::vector<float> a(256);
    const std::vector<float> b(256, 0.0f);
    instruments::scope_frame frame;
    int frames = 0;
    double worst = 0.0;
    for (index_type n = 0; frames < 100 && n < 20 * c.fs;) {
      for (auto& x : a) {
        x = static_cast<float>(
            c.amplitude * std::sin(2.0 * std::numbers::pi * c.f * n / c.fs) +
            noise(rng));
        ++n;
      }
      t.scope->push(a, b);
      if (t.scope->render(frame)) {
        ++frames;
        worst = std::max(worst, std::fabs(crossing_near_zero(
                                    frame.traces[0], s.trigger.level, c.edge)));
      }
    }
    EXPECT_EQ(frames, 100) << "fs = " << c.fs << ", f = " << c.f;
    EXPECT_LT(worst, 1e-6) << "fs = " << c.fs << ", f = " << c.f;
  }
}

// ---------------------------------------------------------------------------
// Exploring the history, running and stopped (FR-6, FR-7)
// ---------------------------------------------------------------------------

// Stopped, new signal is ignored and render() gives nothing new; a new
// scale redraws the last triggered frame around the same event.
TEST(OscilloscopeExploreTest, StoppedRedrawsTheLastFrameWithNewScales) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::normal);
  t.scope->configure(s);
  scope_frame frame;
  ASSERT_GT(run(*t.scope, fs, 0.3, 0, sine_of(400, fs), constant(0.0f), frame),
            0);

  s.running = false;
  t.scope->configure(s);
  t.scope->render(frame);  // same frame, now stopped
  EXPECT_EQ(
      run(*t.scope, fs, 0.2, 14400, sine_of(400, fs), constant(0.0f), frame),
      0);

  s.seconds_per_division = 2e-3;
  t.scope->configure(s);
  ASSERT_TRUE(t.scope->render(frame));
  EXPECT_TRUE(frame.triggered);
  EXPECT_NEAR(frame.traces[0].front().time, -10e-3, 2e-5);
  EXPECT_NEAR(value_at(frame.traces[0], 0.0), 0.2f, 0.01f);
  EXPECT_FALSE(t.scope->render(frame));  // nothing changed since
}

// Stopped, the screen can move back along the last 10 s.  The signal is a
// slow ramp x(t) = t / 20 s, so each instant has its own value: a screen
// 9.9 s in the past shows the value of that instant.
TEST(OscilloscopeExploreTest, StoppedScreenLooksBackTenSeconds) {
  for (double fs : {8000.0, 48000.0}) {
    scope_under_test t;
    t.scope->prepare(fs);
    auto s = mode_settings(scope_trigger_mode::off);
    t.scope->configure(s);
    const auto ramp_of = [fs](double n) {
      return static_cast<float>(n / (20.0 * fs));
    };
    scope_frame frame;
    run(*t.scope, fs, 12.0, 0, ramp_of, ramp_of, frame);
    const double newest = value_at(frame.traces[0], 0.0);

    s.running = false;
    s.horizontal_position = -9.9;
    t.scope->configure(s);
    ASSERT_TRUE(t.scope->render(frame));
    ASSERT_FALSE(frame.traces[0].empty()) << "fs = " << fs;
    // The reference stays; time -9.9 s is now in the middle of the screen.
    EXPECT_NEAR(frame.traces[0].front().time, -9.905, 2e-4);
    EXPECT_NEAR(value_at(frame.traces[0], -9.9), newest - 9.9 / 20.0, 1e-4);
  }
}

// Stopped before any frame was drawn: new settings draw the newest
// samples instead of nothing.
TEST(OscilloscopeExploreTest, StoppedWithoutAFrameDrawsTheNewestSignal) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::normal);
  t.scope->configure(s);
  scope_frame frame;
  ASSERT_EQ(run(*t.scope, fs, 0.1, 0, constant(0.0f), constant(0.0f), frame),
            0);  // normal mode, no events: no frame
  s.running = false;
  t.scope->configure(s);
  ASSERT_TRUE(t.scope->render(frame));
  EXPECT_FALSE(frame.triggered);
  EXPECT_FALSE(frame.traces[0].empty());
}

// Running, a negative horizontal position shows the past: the screen of a
// free-run frame moves 0.5 s back from its reference.
TEST(OscilloscopeExploreTest, RunningWithNegativePositionShowsThePast) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::off);
  s.horizontal_position = -0.5;
  t.scope->configure(s);
  scope_frame frame;
  ASSERT_GT(run(*t.scope, fs, 1.0, 0, sine_of(300, fs), constant(0.0f), frame),
            0);
  EXPECT_NEAR(frame.traces[0].front().time, -0.505, 2e-5);
  EXPECT_NEAR(frame.traces[0].back().time, -0.495, 2e-5);
}

// ---------------------------------------------------------------------------
// Autoscale through the interface (FR-9, NFR-8)
// ---------------------------------------------------------------------------

// autoscale() proposes settings for the recent signal without applying
// them; once configured, the triggered frame crosses the proposed level.
TEST(OscilloscopeAutoscaleTest, ProposesWithoutApplying) {
  const double fs = 48000.0;
  scope_under_test t;
  t.scope->prepare(fs);
  auto s = mode_settings(scope_trigger_mode::normal);
  s.trigger.level = 0.9f;  // above the signal: never triggers
  t.scope->configure(s);
  scope_frame frame;
  const auto signal = [fs](double n) {
    return static_cast<float>(
        0.1 + 0.05 * std::sin(2.0 * std::numbers::pi * 250.0 * n / fs));
  };
  EXPECT_EQ(run(*t.scope, fs, 0.4, 0, signal, constant(0.0f), frame), 0);

  const auto proposal = t.scope->autoscale();
  EXPECT_NEAR(proposal.trigger.level, 0.1f, 1e-3f);
  const double fill = 0.1 / (8.0 * proposal.fs_per_division[0]);
  EXPECT_GE(fill, 0.3);
  EXPECT_LE(fill, 0.8);
  const double periods = 10.0 * proposal.seconds_per_division * 250.0;
  EXPECT_GE(periods, 2.0);
  EXPECT_LE(periods, 6.0);
  // Not applied yet: still no frame with the old level.
  EXPECT_EQ(run(*t.scope, fs, 0.1, 19200, signal, constant(0.0f), frame), 0);

  t.scope->configure(proposal);
  ASSERT_GT(run(*t.scope, fs, 0.3, 24000, signal, constant(0.0f), frame), 0);
  EXPECT_TRUE(frame.triggered);
  EXPECT_NEAR(value_at(frame.traces[0], 0.0), 0.1f, 2e-3f);
}

// ---------------------------------------------------------------------------
// Acceptance tests (M1-09)
//
// Like the professor's evaluation harness, these tests use the oscilloscope
// only through its interface (made by the factory), with synthetic signals,
// several sampling rates, several widths P and several scales.  Each test
// checks one non-functional requirement with its tolerance in every case
// (the evaluation asks for at least 90 % of the cases).
// ---------------------------------------------------------------------------

namespace {

/// Feeds @p seconds of a{n} = fa(n), b{n} = fb(n) from absolute index
/// @p first in blocks of @p block, calling @p on_frame(frame, end) after
/// every render() that hands over a frame, with end the index after the
/// last sample pushed.  Returns the index after the last sample.
template <typename FA, typename FB, typename OnFrame>
index_type feed(instruments::oscilloscope& scope, double fs, double seconds,
                index_type first, std::size_t block, FA fa, FB fb,
                OnFrame on_frame) {
  const auto total = static_cast<std::size_t>(seconds * fs);
  std::vector<float> a;
  std::vector<float> b;
  scope_frame frame;
  for (std::size_t done = 0; done < total;) {
    const std::size_t n = std::min(block, total - done);
    a.resize(n);
    b.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      const auto k = static_cast<double>(first) + static_cast<double>(done + i);
      a[i] = fa(k);
      b[i] = fb(k);
    }
    scope.push(a, b);
    done += n;
    if (scope.render(frame)) {
      on_frame(frame, first + static_cast<index_type>(done));
    }
  }
  return first + static_cast<index_type>(total);
}

/// Largest 1-2-5 horizontal scale whose screen spans fewer than @p width
/// samples at @p fs (so the trace is interpolated, NFR-4).
double scale_with_fewer_samples_than(std::size_t width, double fs) {
  const auto& scales = instruments::time_scales();
  std::size_t i =
      scales.index_at_most(static_cast<double>(width) / (10.0 * fs));
  while (i > 0 && 10.0 * scales.at(i) * fs >= static_cast<double>(width)) {
    --i;
  }
  return scales.at(i);
}

}  // namespace

// NFR-4: with fewer samples on screen than P, every vertex of the trace of
// a sine with F <= 0.4 F_s is within 1 % of the amplitude of the continuous
// sine at that instant.  Normal mode, rising at 0: the reference instant
// is a rising zero of the sine, so the continuous value at trace time t is
// A sin(2 pi F t).  Frames are checked once the signal is long enough to
// fill the screen (after 0.15 s), as the evaluation feeds signal before
// measuring.
TEST(OscilloscopeAcceptanceTest, Nfr4TraceFidelity) {
  const double amplitude = 0.5;
  for (double fs : {22050.0, 44100.0, 48000.0, 96000.0}) {
    for (std::size_t width : {640u, 1000u, 1920u}) {
      for (double ratio : {0.05, 0.2, 0.4}) {
        const double f = ratio * fs;
        scope_under_test t;
        t.scope->prepare(fs);
        scope_settings s;
        s.width = width;
        s.seconds_per_division = scale_with_fewer_samples_than(width, fs);
        s.trigger_mode = scope_trigger_mode::normal;
        s.visible = {true, false};
        t.scope->configure(s);

        double worst = 0.0;
        std::size_t frames = 0;
        std::size_t fewest = std::numeric_limits<std::size_t>::max();
        feed(
            *t.scope, fs, 0.25, 0, 256,
            [&](double n) {
              return static_cast<float>(
                  amplitude * std::sin(2.0 * std::numbers::pi * f * n / fs));
            },
            constant(0.0f),
            [&](const scope_frame& frame, index_type end) {
              if (static_cast<double>(end) < 0.15 * fs) {
                return;  // the screen must lie inside the signal
              }
              ++frames;
              fewest = std::min(fewest, frame.traces[0].size());
              for (const auto& v : frame.traces[0]) {
                const double exact =
                    amplitude * std::sin(2.0 * std::numbers::pi * f * v.time);
                worst = std::max(worst, std::fabs(v.value - exact));
              }
            });
        ASSERT_GT(frames, 0u)
            << "fs " << fs << ", P " << width << ", F/Fs " << ratio;
        EXPECT_GE(fewest, width);  // FR-10: at least one vertex per point
        EXPECT_LE(worst, 0.01 * amplitude)
            << "fs " << fs << ", P " << width << ", F/Fs " << ratio;
      }
    }
  }
}

// NFR-5: at every horizontal scale (10 us/div to 1 s/div), a pulse of one
// sample of amplitude a produces a vertex of value a +- 1 %.  The pulse
// triggers the frame (normal mode, level a / 2) with the trigger in the
// middle of the screen, so the pulse is on screen at any scale.  The pulse
// comes after the trigger's warm-up (0.1 s).
TEST(OscilloscopeAcceptanceTest, Nfr5BriefEventsAtEveryScale) {
  const float a = 0.7f;
  for (double fs : {44100.0, 48000.0}) {
    for (std::size_t width : {640u, 1920u}) {
      for (const double scale : instruments::time_scales().values()) {
        scope_under_test t;
        t.scope->prepare(fs);
        scope_settings s;
        s.width = width;
        s.seconds_per_division = scale;
        s.trigger_mode = scope_trigger_mode::normal;
        s.trigger.level = 0.5f * a;
        s.visible = {true, false};
        t.scope->configure(s);

        const auto pulse = static_cast<index_type>(0.12 * fs);
        float highest = 0.0f;
        std::size_t frames = 0;
        const double seconds = 0.12 + 6.0 * scale + 0.01;
        feed(
            *t.scope, fs, seconds, 0, 4096,
            [&](double n) {
              return n == static_cast<double>(pulse) ? a : 0.0f;
            },
            constant(0.0f),
            [&](const scope_frame& frame, index_type) {
              ++frames;
              for (const auto& v : frame.traces[0]) {
                highest = std::max(highest, v.value);
              }
            });
        ASSERT_GT(frames, 0u)
            << "fs " << fs << ", P " << width << ", scale " << scale;
        EXPECT_NEAR(highest, a, 0.01f * a)
            << "fs " << fs << ", P " << width << ", scale " << scale;
      }
    }
  }
}

// NFR-7: sines of 50 Hz to 1 kHz with SNR 20 dB on A (the trigger source),
// and the same sine without noise on B.  Every triggered frame must put a
// crossing of the noiseless signal (B) by the level, with the chosen
// slope, within 10 % of a period of the trigger instant (time 0).
TEST(OscilloscopeAcceptanceTest, Nfr7TriggerRobustness) {
  struct test_case {
    double fs, f, amplitude, level_ratio;
    instruments::slope edge;
  };
  const test_case cases[] = {
      {44100.0, 50.0, 0.8, 0.0, instruments::slope::rising},
      {44100.0, 1000.0, 0.05, 0.5, instruments::slope::falling},
      {48000.0, 120.0, 0.3, -0.5, instruments::slope::rising},
      {48000.0, 440.0, 1.0, 0.5, instruments::slope::rising},
      {48000.0, 1000.0, 0.5, -0.5, instruments::slope::falling},
      {96000.0, 50.0, 0.1, 0.5, instruments::slope::falling},
      {96000.0, 300.0, 0.8, -0.5, instruments::slope::falling},
      {96000.0, 1000.0, 0.2, 0.0, instruments::slope::rising},
  };
  for (const auto& c : cases) {
    scope_under_test t;
    t.scope->prepare(c.fs);
    scope_settings s;
    s.seconds_per_division = instruments::time_scales().nearest(0.2 / c.f);
    s.trigger_mode = scope_trigger_mode::normal;
    s.trigger.level = static_cast<float>(c.level_ratio * c.amplitude);
    s.trigger.edge = c.edge;
    t.scope->configure(s);

    std::mt19937 rng(9);
    std::normal_distribution<double> noise(
        0.0, c.amplitude / (10.0 * std::sqrt(2.0)));  // SNR 20 dB
    const auto clean = [&](double n) {
      return c.amplitude * std::sin(2.0 * std::numbers::pi * c.f * n / c.fs);
    };
    const double period = 1.0 / c.f;
    std::size_t frames = 0;
    double worst = 0.0;
    feed(
        *t.scope, c.fs, 1.2, 0, 512,
        [&](double n) { return static_cast<float>(clean(n) + noise(rng)); },
        [&](double n) { return static_cast<float>(clean(n)); },
        [&](const scope_frame& frame, index_type) {
          ++frames;
          const double tc =
              crossing_near_zero(frame.traces[1], s.trigger.level, c.edge);
          worst = std::max(worst, std::fabs(tc) / period);
        });
    ASSERT_GT(frames, 10u) << "fs " << c.fs << ", f " << c.f;
    EXPECT_LT(worst, 0.10) << "fs " << c.fs << ", f " << c.f << ", level "
                           << c.level_ratio;
  }
}

// NFR-8 through the interface: after 0.5 s of a periodic signal (20 Hz to
// 10 kHz, 0.01 to 1 FS, sine or square), autoscale() proposes a vertical
// scale with the peak-to-peak between 30 % and 80 % of the height, 2 to 6
// periods on screen and the level in the central half of the excursion.
TEST(OscilloscopeAcceptanceTest, Nfr8Autoscale) {
  for (double fs : {44100.0, 96000.0}) {
    for (double f : {20.0, 100.0, 1000.0, 10000.0}) {
      for (double amplitude : {0.01, 0.3, 1.0}) {
        for (bool square : {false, true}) {
          const auto signal = [&](double n) {
            const double sine = std::sin(2.0 * std::numbers::pi * f * n / fs);
            return static_cast<float>(
                amplitude * (square ? (sine >= 0.0 ? 1.0 : -1.0) : sine));
          };
          scope_under_test t;
          t.scope->prepare(fs);
          feed(*t.scope, fs, 0.5, 0, 1024, signal, signal,
               [](const scope_frame&, index_type) {});
          const auto p = t.scope->autoscale();
          for (std::size_t c = 0; c < 2; ++c) {
            const double fill = 2.0 * amplitude / (8.0 * p.fs_per_division[c]);
            EXPECT_GE(fill, 0.3) << "fs " << fs << ", f " << f << ", A "
                                 << amplitude << ", square " << square;
            EXPECT_LE(fill, 0.8) << "fs " << fs << ", f " << f << ", A "
                                 << amplitude << ", square " << square;
          }
          const double periods = 10.0 * p.seconds_per_division * f;
          EXPECT_GE(periods, 2.0) << "fs " << fs << ", f " << f;
          EXPECT_LE(periods, 6.0) << "fs " << fs << ", f " << f;
          EXPECT_LE(std::fabs(p.trigger.level), 0.5 * amplitude);
        }
      }
    }
  }
}

// NFR-16: with the trigger off or in automatic mode, the oscilloscope
// hands over a new frame for every 50 ms of signal or less, whatever the
// block size the signal arrives in (render() after every block, blocks
// shorter than 50 ms).  In automatic mode both without events (constant
// signal) and with rare events (5 Hz sine, one event every 200 ms).
TEST(OscilloscopeAcceptanceTest, Nfr16FramePeriod) {
  for (double fs : {44100.0, 96000.0}) {
    for (std::size_t block : {64u, 480u, 2048u}) {
      for (auto mode :
           {scope_trigger_mode::off, scope_trigger_mode::automatic}) {
        for (bool slow_sine : {false, true}) {
          scope_under_test t;
          t.scope->prepare(fs);
          auto s = mode_settings(mode);
          t.scope->configure(s);
          const auto signal =
              slow_sine ? std::function<float(double)>(sine_of(5.0, fs))
                        : std::function<float(double)>(constant(0.0f));
          index_type last_frame = 0;
          index_type longest = 0;
          std::size_t frames = 0;
          feed(*t.scope, fs, 1.0, 0, block, signal, constant(0.0f),
               [&](const scope_frame&, index_type end) {
                 if (frames > 0) {
                   longest = std::max(longest, end - last_frame);
                 }
                 last_frame = end;
                 ++frames;
               });
          EXPECT_GE(frames, 20u) << "fs " << fs << ", block " << block;
          EXPECT_LE(static_cast<double>(longest), 0.05 * fs)
              << "fs " << fs << ", block " << block << ", mode "
              << static_cast<int>(mode) << ", slow sine " << slow_sine;
        }
      }
    }
  }
}
