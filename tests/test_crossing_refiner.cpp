/* Pruebas del refinamiento del cruce: corrige el error de la interpolación
 * lineal con senoidales rápidas, ambas pendientes, con ruido de 60 dB y
 * sin inventar cruces donde no los hay.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar la base de NFR-6: el instante de disparo a menos
 * de 1 µs del cruce real (M1-02).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <random>
#include <vector>

#include "dsp/crossing_refiner.h"
#include "dsp/sample_history.h"
#include "dsp/trigger_detector.h"
#include "dsp/windowed_sinc_interpolator.h"

namespace {

constexpr double PI = std::numbers::pi;

/// History holding A sin(2 pi f n / fs) for n = 0 .. count-1, plus white
/// Gaussian noise of standard deviation @p sigma.
dsp::sample_history sine_history(double f, double fs, double amplitude,
                                 std::size_t count, double sigma = 0.0) {
  std::mt19937 rng(11);
  std::normal_distribution<double> noise(0.0, sigma > 0.0 ? sigma : 1.0);
  std::vector<float> s(count);
  for (std::size_t n = 0; n < count; ++n) {
    s[n] = static_cast<float>(amplitude * std::sin(2.0 * PI * f * n / fs) +
                              (sigma > 0.0 ? noise(rng) : 0.0));
  }
  dsp::sample_history h(count);
  h.push(s);
  return h;
}

/// Exact position (samples) of the k-th crossing of L by A sin(w n), w =
/// 2 pi f / fs, with the given slope.
double exact_crossing(double f, double fs, double amplitude, double level,
                      dsp::trigger_slope slope, int k) {
  const double base = std::asin(level / amplitude);
  const double phase = slope == dsp::trigger_slope::rising ? base : PI - base;
  return (phase + 2.0 * PI * k) * fs / (2.0 * PI * f);
}

/// All coarse crossings the detector finds in the history.
std::vector<double> coarse_crossings(const dsp::sample_history& h, float level,
                                     dsp::trigger_slope slope) {
  dsp::trigger_detector d;
  d.configure(level, slope, 0.05f);
  std::vector<double> out;
  for (auto n = h.begin_index(); n < h.end_index(); ++n) {
    dsp::trigger_event e;
    if (d.process_sample(h.at(n), n, e)) {
      out.push_back(e.position());
    }
  }
  return out;
}

}  // namespace

// 10 kHz at 44.1 kHz with the level at half the amplitude: the straight
// line between samples misses the crossing by more than 1 us, and the
// refinement brings it within 10 ns.
TEST(CrossingRefinerTest, FixesTheErrorOfTheLinearInterpolation) {
  const double fs = 44100.0;
  const double f = 10000.0;
  const auto h = sine_history(f, fs, 0.8, 4000);
  const dsp::windowed_sinc_interpolator interp;
  const auto coarse = coarse_crossings(h, 0.4f, dsp::trigger_slope::rising);
  ASSERT_GT(coarse.size(), 100u);

  double worst_linear = 0.0;
  double worst_refined = 0.0;
  for (double c : coarse) {
    if (c < 100.0 || c > 3900.0) {
      continue;  // keep K samples of margin on both sides
    }
    const int k = static_cast<int>(std::round(
        (c - exact_crossing(f, fs, 0.8, 0.4, dsp::trigger_slope::rising, 0)) *
        f / fs));
    const double exact =
        exact_crossing(f, fs, 0.8, 0.4, dsp::trigger_slope::rising, k);
    const double refined =
        dsp::refine_crossing(interp, h, c, 0.4f, dsp::trigger_slope::rising);
    worst_linear = std::max(worst_linear, std::fabs(c - exact) / fs);
    worst_refined = std::max(worst_refined, std::fabs(refined - exact) / fs);
  }
  EXPECT_GT(worst_linear, 1e-6);
  EXPECT_LT(worst_refined, 1e-8);
}

// The falling slope is refined just as well.
TEST(CrossingRefinerTest, WorksWithTheFallingSlope) {
  const double fs = 48000.0;
  const double f = 7000.0;
  const auto h = sine_history(f, fs, 0.5, 4000);
  const dsp::windowed_sinc_interpolator interp;
  const auto slope = dsp::trigger_slope::falling;
  for (double c : coarse_crossings(h, -0.2f, slope)) {
    if (c < 100.0 || c > 3900.0) {
      continue;
    }
    const double first = exact_crossing(f, fs, 0.5, -0.2, slope, 0);
    const int k = static_cast<int>(std::round((c - first) * f / fs));
    const double exact = exact_crossing(f, fs, 0.5, -0.2, slope, k);
    EXPECT_LT(
        std::fabs(dsp::refine_crossing(interp, h, c, -0.2f, slope) - exact) /
            fs,
        1e-8);
  }
}

// With SNR 60 dB (sigma = A / (1000 sqrt 2)) every refined crossing of a
// 1 to 10 kHz sine stays within 1 us of the noiseless one (NFR-6).
TEST(CrossingRefinerTest, StaysWithinOneMicrosecondWithNoise) {
  const dsp::windowed_sinc_interpolator interp;
  for (double fs : {44100.0, 96000.0}) {
    for (double f : {1000.0, 4000.0, 10000.0}) {
      const double a = 0.3;
      const auto h = sine_history(f, fs, a, 20000, a / (1000.0 * std::sqrt(2)));
      const auto slope = dsp::trigger_slope::rising;
      const double first = exact_crossing(f, fs, a, 0.1, slope, 0);
      double worst = 0.0;
      for (double c : coarse_crossings(h, 0.1f, slope)) {
        if (c < 100.0 || c > 19900.0) {
          continue;
        }
        const int k = static_cast<int>(std::round((c - first) * f / fs));
        const double exact = exact_crossing(f, fs, a, 0.1, slope, k);
        worst = std::max(
            worst,
            std::fabs(dsp::refine_crossing(interp, h, c, 0.1f, slope) - exact) /
                fs);
      }
      EXPECT_LT(worst, 1e-6) << "fs = " << fs << ", f = " << f;
    }
  }
}

// Without a crossing near the coarse position (constant signal), the
// coarse position is returned unchanged.
TEST(CrossingRefinerTest, WithoutACrossingKeepsTheCoarsePosition) {
  const dsp::windowed_sinc_interpolator interp;
  dsp::sample_history h(256);
  h.push(std::vector<float>(256, 0.3f));
  EXPECT_DOUBLE_EQ(
      dsp::refine_crossing(interp, h, 100.4, 0.0f, dsp::trigger_slope::rising),
      100.4);
}
