/* Pruebas de la producción de cuadros del analizador por su interfaz: un
 * cuadro por avance sin importar el troceo de las muestras, X, Y y ambos,
 * cuadro inmediato al reconfigurar, sin H ni disparo hasta M3, y el tiempo
 * de reacción con el tono apareciendo al inicio o después.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26 (M2-05). Verificar las decisiones 1 a 6 de #26 y los
 * criterios de aceptación de M2-05 (NFR-15, NFR-16); las pruebas de
 * aceptación completas del analizador son de #29.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "dsp/frequency_grid.h"
#include "instruments/factory.h"
#include "instruments/spectrum_analyzer.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace {

using instruments::frequency_axis;
using instruments::spectrum_analyzer;
using instruments::spectrum_frame;
using instruments::spectrum_quantity;
using instruments::spectrum_settings;
namespace policy = instruments::spectrum_analyzer_policy;

constexpr double PI = std::numbers::pi;

/// a cos(2 pi f n / fs + phase) for n in [first, first + count); zero
/// before sample @p onset.
std::vector<float> tone(double amplitude, double f, double fs,
                        std::size_t first, std::size_t count,
                        std::size_t onset = 0, double phase = 0.4) {
  std::vector<float> x(count, 0.0F);
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t n = first + i;
    if (n >= onset) {
      x[i] = static_cast<float>(
          amplitude *
          std::cos(2.0 * PI * f * static_cast<double>(n) / fs + phase));
    }
  }
  return x;
}

spectrum_settings view(std::size_t width, double low, double high,
                       frequency_axis axis = frequency_axis::linear,
                       spectrum_quantity quantity = spectrum_quantity::input) {
  spectrum_settings s;
  s.width = width;
  s.low_frequency = low;
  s.high_frequency = high;
  s.axis = axis;
  s.quantity = quantity;
  return s;
}

/// Window and hop of @p s at @p fs, as the analyzer computes them.
policy::timing timing_of(const spectrum_settings& s, double fs) {
  return policy::timing_for(dsp::frequency_grid{
      {s.width, s.low_frequency, s.high_frequency, s.axis}, fs});
}

/// Index of the point nearest to @p f.
std::size_t nearest(const std::vector<instruments::spectrum_point>& points,
                    double f) {
  std::size_t best = 0;
  for (std::size_t k = 1; k < points.size(); ++k) {
    if (std::abs(points[k].frequency - f) <
        std::abs(points[best].frequency - f)) {
      best = k;
    }
  }
  return best;
}

double db(double x) {
  return 20.0 * std::log10(x);
}

std::unique_ptr<spectrum_analyzer> make(double fs, const spectrum_settings& s) {
  auto analyzer = instruments::make_spectrum_analyzer();
  analyzer->prepare(fs);
  analyzer->configure(s);
  return analyzer;
}

TEST(SpectrumFrames, PrepareRejectsAnInvalidSampleRate) {
  auto analyzer = instruments::make_spectrum_analyzer();
  EXPECT_THROW(analyzer->prepare(0.0), std::invalid_argument);
  EXPECT_THROW(analyzer->prepare(-48000.0), std::invalid_argument);
  EXPECT_THROW(analyzer->prepare(std::nan("")), std::invalid_argument);
}

TEST(SpectrumFrames, NoFrameBeforeOneHopOfSignal) {
  const double fs = 48000.0;
  const auto s = view(1001, 0.0, 20000.0);
  auto analyzer = make(fs, s);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame));
  const std::size_t hop = timing_of(s, fs).hop_length;
  const auto x = tone(0.5, 1000.0, fs, 0, hop - 1);
  analyzer->push(x, x);
  EXPECT_FALSE(analyzer->render(frame));
  const auto one = tone(0.5, 1000.0, fs, hop - 1, 1);
  analyzer->push(one, one);
  EXPECT_TRUE(analyzer->render(frame));
  EXPECT_FALSE(analyzer->render(frame)) << "same frame twice";
}

// NFR-16: one frame per hop of signal (hop <= 50 ms), with the samples in
// chunks of any size; the hop is T/4 in a wide view and 50 ms in a narrow
// one.
TEST(SpectrumFrames, OneFramePerHopWhateverTheChunking) {
  const double fs = 48000.0;
  std::mt19937 rng{26};
  std::uniform_int_distribution<std::size_t> chunk{1, 1500};
  for (const auto& s : {view(1001, 0.0, 20000.0), view(1001, 990.0, 1010.0)}) {
    const auto t = timing_of(s, fs);
    ASSERT_LE(t.hop_seconds, 0.1);
    auto analyzer = make(fs, s);
    spectrum_frame frame;
    std::size_t pushed = 0;
    std::size_t frames = 0;
    std::size_t last_frame_at = 0;
    const auto total = static_cast<std::size_t>(fs);  // 1 s
    while (pushed < total) {
      const std::size_t n = std::min(t.hop_length - 1, chunk(rng));
      const auto x = tone(0.5, 1000.0, fs, pushed, std::min(n, total - pushed));
      analyzer->push(x, x);
      pushed += x.size();
      if (analyzer->render(frame)) {
        ++frames;
        EXPECT_LE(pushed - last_frame_at, 2 * t.hop_length);
        last_frame_at = pushed;
      }
    }
    // Chunks shorter than a hop: no boundary is skipped.
    EXPECT_EQ(frames, total / t.hop_length);
  }
}

TEST(SpectrumFrames, FramesDoNotDependOnTheChunking) {
  const double fs = 44100.0;
  const auto s = view(500, 100.0, 5000.0, frequency_axis::logarithmic,
                      spectrum_quantity::both);
  const std::size_t total = 30000;
  const auto a = tone(0.5, 440.0, fs, 0, total);
  const auto b = tone(0.1, 2000.0, fs, 0, total);
  spectrum_frame frames[2];
  const std::size_t chunks[2] = {37, 4096};
  for (int r = 0; r < 2; ++r) {
    auto analyzer = make(fs, s);
    for (std::size_t i = 0; i < total; i += chunks[r]) {
      const std::size_t n = std::min(chunks[r], total - i);
      analyzer->push(std::span(a).subspan(i, n), std::span(b).subspan(i, n));
    }
    ASSERT_TRUE(analyzer->render(frames[r]));
  }
  ASSERT_EQ(frames[0].points.size(), frames[1].points.size());
  for (std::size_t k = 0; k < frames[0].points.size(); ++k) {
    EXPECT_EQ(frames[0].points[k].magnitude, frames[1].points[k].magnitude);
    EXPECT_EQ(frames[0].output_points[k].magnitude,
              frames[1].output_points[k].magnitude);
  }
}

// FR-11: X, Y or both, each from its own channel, on the points of the
// view (FR-12) and calibrated (FR-13).
TEST(SpectrumFrames, InputOutputAndBoth) {
  const double fs = 48000.0;
  const std::size_t total = 24000;  // 0.5 s
  const auto a = tone(0.5, 1000.0, fs, 0, total);
  const auto b = tone(0.25, 3000.0, fs, 0, total);
  auto check = [&](const std::vector<instruments::spectrum_point>& points,
                   double f, double amplitude) {
    ASSERT_EQ(points.size(), 1001U);
    EXPECT_DOUBLE_EQ(points.front().frequency, 0.0);
    EXPECT_DOUBLE_EQ(points.back().frequency, 20000.0);
    const auto peak = std::max_element(
        points.begin(), points.end(),
        [](const auto& p, const auto& q) { return p.magnitude < q.magnitude; });
    EXPECT_NEAR(peak->frequency, f, 20.0);
    EXPECT_NEAR(db(peak->magnitude), db(amplitude), 0.5);
  };
  for (const auto q : {spectrum_quantity::input, spectrum_quantity::output,
                       spectrum_quantity::both}) {
    auto analyzer =
        make(fs, view(1001, 0.0, 20000.0, frequency_axis::linear, q));
    analyzer->push(a, b);
    spectrum_frame frame;
    ASSERT_TRUE(analyzer->render(frame));
    EXPECT_FALSE(frame.phase_valid);
    EXPECT_FALSE(frame.triggered);
    if (q == spectrum_quantity::output) {
      check(frame.points, 3000.0, 0.25);
      EXPECT_TRUE(frame.output_points.empty());
    } else {
      check(frame.points, 1000.0, 0.5);
      if (q == spectrum_quantity::both) {
        check(frame.output_points, 3000.0, 0.25);
      } else {
        EXPECT_TRUE(frame.output_points.empty());
      }
    }
  }
}

TEST(SpectrumFrames, ResponseGivesNoFrameUntilM3) {
  const double fs = 48000.0;
  auto analyzer = make(fs, view(1001, 0.0, 20000.0, frequency_axis::linear,
                                spectrum_quantity::response));
  const auto x = tone(0.5, 1000.0, fs, 0, 24000);
  analyzer->push(x, x);
  spectrum_frame frame;
  EXPECT_FALSE(analyzer->render(frame));
}

TEST(SpectrumFrames, NewSettingsGiveAFrameAtOnce) {
  const double fs = 48000.0;
  auto analyzer = make(fs, view(1001, 0.0, 20000.0));
  const auto a = tone(0.5, 1000.0, fs, 0, 24000);
  const auto b = tone(0.25, 3000.0, fs, 0, 24000);
  analyzer->push(a, b);
  spectrum_frame frame;
  ASSERT_TRUE(analyzer->render(frame));
  ASSERT_FALSE(analyzer->render(frame));

  // New view: rebuilt, and a frame without new samples.
  analyzer->configure(view(201, 500.0, 1500.0));
  ASSERT_TRUE(analyzer->render(frame));
  ASSERT_EQ(frame.points.size(), 201U);
  EXPECT_DOUBLE_EQ(frame.points.front().frequency, 500.0);
  EXPECT_NEAR(frame.points[nearest(frame.points, 1000.0)].magnitude, 0.5, 0.03);

  // Only the quantity: same view, other channel.
  analyzer->configure(view(201, 500.0, 1500.0, frequency_axis::linear,
                           spectrum_quantity::output));
  ASSERT_TRUE(analyzer->render(frame));
  EXPECT_LT(frame.points[nearest(frame.points, 1000.0)].magnitude, 1e-3F);
}

// NFR-15: with a linear axis, the magnitude at a tone that appears stays
// within 1 dB of its final value from 3 / ΔFr + 0.1 s after it appears,
// in signal time.  The tone appears at the very start (the history is
// still filling) and later, in a wide and in a narrow view.
TEST(SpectrumFrames, ReactionTimeFromTheStartAndLater) {
  const double fs = 48000.0;
  std::mt19937 rng{2026};
  for (const auto& s : {view(1001, 0.0, 24000.0), view(1001, 990.0, 1010.0)}) {
    const auto t = timing_of(s, fs);
    const double f =
        s.low_frequency + 0.37 * (s.high_frequency - s.low_frequency);
    const double limit = 3.0 / t.resolution + 0.1;
    std::uniform_real_distribution<double> later{1.0, 1.0 + t.hop_seconds};
    for (const double onset_s : {0.0, t.window_seconds + later(rng)}) {
      SCOPED_TRACE(testing::Message()
                   << s.low_frequency << "-" << s.high_frequency
                   << " Hz, onset " << onset_s << " s");
      const auto onset = static_cast<std::size_t>(onset_s * fs);
      const auto total = static_cast<std::size_t>(
          (onset_s + limit + 2.0 * t.window_seconds) * fs);
      auto analyzer = make(fs, s);
      spectrum_frame frame;
      std::vector<std::pair<double, double>> level;  // (time, dB)
      std::size_t k = 0;
      for (std::size_t i = 0; i < total; i += t.hop_length) {
        const std::size_t n = std::min(t.hop_length, total - i);
        const auto x = tone(0.5, f, fs, i, n, onset);
        analyzer->push(x, x);
        if (analyzer->render(frame)) {
          if (level.empty()) {
            k = nearest(frame.points, f);
          }
          level.emplace_back(static_cast<double>(i + n) / fs - onset_s,
                             db(frame.points[k].magnitude));
        }
      }
      ASSERT_FALSE(level.empty());
      const double final_db = level.back().second;
      EXPECT_NEAR(final_db, db(0.5), 0.5);
      // First time from which every frame stays within 1 dB.
      double settled = level.front().first;
      for (const auto& [time, value] : level) {
        if (std::abs(value - final_db) > 1.0) {
          settled = time + t.hop_seconds;
        }
      }
      EXPECT_LE(settled, limit);
    }
  }
}

}  // namespace
