/* Pruebas del estimador de la respuesta H: ventana mínima, puesta al día
 * de las ventanas pendientes independiente del troceo, ganancia de un
 * sistema conocido y ventanas fuera del historial.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03): plan de pruebas acordado antes de implementar.
 *
 * Modificación: ventanas desde un instante y promedio asentado.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #36 (M3-06): H con disparo promedia solo las ventanas que
 * empiezan después del disparo, y el modo único espera el promedio
 * asentado.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <span>
#include <vector>

#include "dsp/frequency_grid.h"
#include "dsp/sample_history.h"
#include "instruments/response_estimator.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace {

using instruments::response_estimator;
namespace policy = instruments::spectrum_analyzer_policy;

constexpr double FS = 48000.0;

dsp::frequency_grid grid(double low, double high) {
  dsp::frequency_view v;
  v.width = 500;
  v.low_frequency = low;
  v.high_frequency = high;
  return {v, FS};
}

std::vector<float> noise(std::size_t count, unsigned seed) {
  std::mt19937 rng(seed);
  std::normal_distribution<float> g(0.0F, 0.1F);
  std::vector<float> x(count);
  for (float& v : x) {
    v = g(rng);
  }
  return x;
}

/// Histories sized as the analyzer sizes them.
struct histories {
  dsp::sample_history a;
  dsp::sample_history b;
  histories() {
    a.reserve(policy::history_length(FS));
    b.reserve(policy::history_length(FS));
  }
  void push(std::span<const float> x, std::span<const float> y) {
    a.push(x);
    b.push(y);
  }
};

TEST(ResponseEstimator, WindowHasTheMinimumLength) {
  response_estimator wide;
  wide.rebuild(grid(0.0, FS / 2.0));  // its view uses 62.5 ms
  EXPECT_EQ(wide.window_length(),
            static_cast<std::size_t>(policy::MIN_RESPONSE_WINDOW_SECONDS * FS));
  EXPECT_LE(static_cast<double>(wide.hop_length()),
            policy::MAX_HOP_SECONDS * FS);

  response_estimator narrow;
  const auto g = grid(990.0, 1010.0);  // its view needs a longer window
  narrow.rebuild(g);
  EXPECT_EQ(narrow.window_length(), policy::timing_for(g).window_length);
  EXPECT_GT(narrow.window_length(), wide.window_length());
}

TEST(ResponseEstimator, GainOfAKnownSystem) {
  const auto g = grid(0.0, FS / 2.0);
  response_estimator h;
  h.rebuild(g);
  histories hist;
  const auto x = noise(static_cast<std::size_t>(FS), 1);
  std::vector<float> y(x.size());
  std::ranges::transform(x, y.begin(), [](float v) { return 0.5F * v; });
  hist.push(x, y);
  EXPECT_GT(h.catch_up(hist.a, hist.b, hist.a.end_index()), 10U);
  std::vector<instruments::spectrum_point> points;
  h.fill(g.points(), points);
  ASSERT_EQ(points.size(), g.size());
  for (const auto& p : points) {
    EXPECT_NEAR(p.magnitude, 0.5F, 1e-4F) << p.frequency;
    EXPECT_NEAR(p.phase, 0.0F, 1e-2F) << p.frequency;
  }
}

TEST(ResponseEstimator, IndependentOfTheChunking) {
  const auto g = grid(0.0, 5000.0);
  const auto x = noise(static_cast<std::size_t>(1.5 * FS), 2);
  const auto y = noise(x.size(), 3);
  std::vector<instruments::spectrum_point> results[2];
  for (int run = 0; run < 2; ++run) {
    response_estimator h;
    h.rebuild(g);
    histories hist;
    const std::size_t chunk = run == 0 ? x.size() : 777;
    for (std::size_t i = 0; i < x.size(); i += chunk) {
      const std::size_t count = std::min(chunk, x.size() - i);
      hist.push(std::span<const float>(x).subspan(i, count),
                std::span<const float>(y).subspan(i, count));
      h.catch_up(hist.a, hist.b, hist.a.end_index());
    }
    h.fill(g.points(), results[run]);
  }
  ASSERT_EQ(results[0].size(), results[1].size());
  for (std::size_t k = 0; k < results[0].size(); ++k) {
    EXPECT_FLOAT_EQ(results[0][k].magnitude, results[1][k].magnitude);
    EXPECT_FLOAT_EQ(results[0][k].phase, results[1][k].phase);
  }
}

TEST(ResponseEstimator, WindowOutsideTheHistoryIsNotAdded) {
  response_estimator h;
  h.rebuild(grid(0.0, FS / 2.0));
  histories hist;
  const auto x = noise(h.window_length() - 1, 4);
  hist.push(x, x);
  EXPECT_EQ(h.catch_up(hist.a, hist.b, hist.a.end_index()), 0U);
  EXPECT_FALSE(h.add_window(hist.a, hist.b, hist.a.end_index()));
  EXPECT_EQ(h.count(), 0U);
}

TEST(ResponseEstimator, ResetStartsAgain) {
  response_estimator h;
  h.rebuild(grid(0.0, FS / 2.0));
  histories hist;
  const auto x = noise(static_cast<std::size_t>(0.5 * FS), 5);
  hist.push(x, x);
  ASSERT_GT(h.catch_up(hist.a, hist.b, hist.a.end_index()), 0U);
  h.reset();
  EXPECT_EQ(h.count(), 0U);
  // The windows still in the history are averaged again.
  EXPECT_GT(h.catch_up(hist.a, hist.b, hist.a.end_index()), 0U);
}

TEST(ResponseEstimator, WindowsStartAtTheGivenSample) {
  response_estimator from_start;
  response_estimator later;
  from_start.rebuild(grid(0.0, FS / 2.0));
  later.rebuild(grid(0.0, FS / 2.0));
  histories hist;
  const auto x = noise(static_cast<std::size_t>(1.5 * FS), 6);
  hist.push(x, x);
  const auto all = from_start.catch_up(hist.a, hist.b, hist.a.end_index());
  const auto start = static_cast<response_estimator::index_type>(0.5 * FS);
  const auto after = later.catch_up(hist.a, hist.b, hist.a.end_index(), start);
  // Windows end at multiples of the hop; those starting before start are
  // left out.
  const auto hop = static_cast<std::size_t>(later.hop_length());
  EXPECT_LT(after, all);
  EXPECT_NEAR(static_cast<double>(all - after),
              static_cast<double>(start) / static_cast<double>(hop), 1.0);
}

TEST(ResponseEstimator, SettlesAfterItsMemory) {
  response_estimator h;
  h.rebuild(grid(0.0, FS / 2.0));
  histories hist;
  // One window per hop of RESPONSE_MEMORY_SECONDS: 2 s / 50 ms = 40.
  const auto memory =
      static_cast<std::size_t>(std::ceil(policy::RESPONSE_MEMORY_SECONDS * FS /
                                         static_cast<double>(h.hop_length())));
  const auto x = noise(static_cast<std::size_t>(4.0 * FS), 7);
  for (std::size_t i = 0; i < x.size(); i += h.hop_length()) {
    const auto block = std::span<const float>(x).subspan(
        i, std::min(h.hop_length(), x.size() - i));
    hist.push(block, block);
    h.catch_up(hist.a, hist.b, hist.a.end_index());
    ASSERT_EQ(h.settled(), h.count() >= memory) << h.count() << " windows";
    if (h.settled()) {
      EXPECT_EQ(h.count(), memory) << "settles at the first full memory";
      return;
    }
  }
  FAIL() << "never settled";
}

}  // namespace
