/* Pruebas del eje de frecuencia: puntos, celdas, separación local y
 * corrección de vistas inválidas, con eje lineal y logarítmico y varias Fs.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-02 (#23). Verificar FR-12 (P puntos uniformes en la escala
 * del eje, F1 y F2 incluidos, límites de la vista) sin Fs fija (CON-6).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

#include "dsp/frequency_grid.h"

namespace {

using dsp::frequency_grid;
using dsp::frequency_view;
using instruments::frequency_axis;

constexpr double REL_TOL = 1e-12;

frequency_view lin(std::size_t p, double f1, double f2) {
  return {p, f1, f2, frequency_axis::linear};
}

frequency_view log_view(std::size_t p, double f1, double f2) {
  return {p, f1, f2, frequency_axis::logarithmic};
}

/// Sampling rates of the tests: none of them is special to the code.
class FrequencyGridFs : public ::testing::TestWithParam<double> {};

INSTANTIATE_TEST_SUITE_P(SampleRates, FrequencyGridFs,
                         ::testing::Values(8000.0, 32000.0, 44100.0, 48000.0,
                                           96000.0));

// ------------------------------------------------------------------ points

TEST_P(FrequencyGridFs, LinearPointsAreUniformAndIncludeBothEnds) {
  const double fs = GetParam();
  const double f1 = 0.1 * fs / 2;
  const double f2 = 0.7 * fs / 2;
  for (std::size_t p : {2u, 3u, 128u, 1000u, 1999u}) {
    const frequency_grid g(lin(p, f1, f2), fs);
    ASSERT_EQ(g.size(), p);
    EXPECT_EQ(g.points().front(), f1);
    EXPECT_EQ(g.points().back(), f2);
    const double step = (f2 - f1) / static_cast<double>(p - 1);
    for (std::size_t k = 1; k < p; ++k) {
      EXPECT_NEAR(g.points()[k] - g.points()[k - 1], step, step * 1e-9)
          << "p=" << p << " k=" << k;
    }
  }
}

TEST_P(FrequencyGridFs, LogPointsAreUniformInLogAndIncludeBothEnds) {
  const double fs = GetParam();
  const double f1 = 10.0;
  const double f2 = fs / 2;
  for (std::size_t p : {2u, 3u, 640u, 2000u}) {
    const frequency_grid g(log_view(p, f1, f2), fs);
    ASSERT_EQ(g.size(), p);
    EXPECT_EQ(g.points().front(), f1);
    EXPECT_EQ(g.points().back(), f2);
    const double ratio = std::pow(f2 / f1, 1.0 / static_cast<double>(p - 1));
    for (std::size_t k = 1; k < p; ++k) {
      EXPECT_NEAR(g.points()[k] / g.points()[k - 1], ratio, ratio * 1e-9)
          << "p=" << p << " k=" << k;
    }
  }
}

TEST(FrequencyGrid, NarrowViewOfTwentyHertzHasExactEnds) {
  // The 20 Hz view of the report (section 4, plot 1).
  const frequency_grid g(lin(2000, 990.0, 1010.0), 48000.0);
  EXPECT_EQ(g.points().front(), 990.0);
  EXPECT_EQ(g.points().back(), 1010.0);
  EXPECT_NEAR(g.min_spacing(), 20.0 / 1999.0, 1e-12);
}

// ------------------------------------------------------------------- cells

TEST_P(FrequencyGridFs, CellsTileTheAxisAndContainTheirPoint) {
  const double fs = GetParam();
  for (const auto& v :
       {lin(500, 100.0, 0.4 * fs), log_view(500, 20.0, 0.4 * fs)}) {
    const frequency_grid g(v, fs);
    ASSERT_EQ(g.edges().size(), g.size() + 1);
    for (std::size_t k = 0; k < g.size(); ++k) {
      EXPECT_LT(g.edges()[k], g.points()[k]);
      EXPECT_GT(g.edges()[k + 1], g.points()[k]);
    }
  }
}

TEST(FrequencyGrid, LinearEdgesAreArithmeticMidpoints) {
  const frequency_grid g(lin(5, 1000.0, 2000.0), 48000.0);
  const std::vector<double> expected{875.0,  1125.0, 1375.0,
                                     1625.0, 1875.0, 2125.0};
  ASSERT_EQ(g.edges().size(), expected.size());
  for (std::size_t k = 0; k < expected.size(); ++k) {
    EXPECT_NEAR(g.edges()[k], expected[k], 1e-9) << "k=" << k;
  }
}

TEST(FrequencyGrid, LogEdgesAreGeometricMidpoints) {
  // 96 kHz so that the outer edge (about 31.6 kHz) is not clipped; the
  // clipping is checked in OuterEdgesAreClippedToZeroAndNyquist.
  const frequency_grid g(log_view(3, 100.0, 10000.0), 96000.0);
  // Points 100, 1000, 10000: ratio 10, half ratio sqrt(10).
  const double h = std::sqrt(10.0);
  const std::vector<double> expected{100.0 / h, 100.0 * h, 1000.0 * h,
                                     10000.0 * h};
  ASSERT_EQ(g.edges().size(), expected.size());
  for (std::size_t k = 0; k < expected.size(); ++k) {
    EXPECT_NEAR(g.edges()[k], expected[k], expected[k] * REL_TOL) << "k=" << k;
  }
}

TEST_P(FrequencyGridFs, OuterEdgesAreClippedToZeroAndNyquist) {
  const double fs = GetParam();
  const frequency_grid g(lin(100, 0.0, fs / 2), fs);
  EXPECT_EQ(g.edges().front(), 0.0);
  EXPECT_EQ(g.edges().back(), fs / 2);
}

// ----------------------------------------------------------------- spacing

TEST(FrequencyGrid, LinearSpacingIsTheStep) {
  const frequency_grid g(lin(1000, 0.0, 24000.0), 48000.0);
  const double step = 24000.0 / 999.0;
  for (double d : g.spacing()) {
    EXPECT_NEAR(d, step, step * 1e-9);
  }
  EXPECT_NEAR(g.min_spacing(), step, step * 1e-9);
}

TEST(FrequencyGrid, LogSpacingGrowsAndIsSmallestAtTheLowEnd) {
  const frequency_grid g(log_view(1000, 10.0, 24000.0), 48000.0);
  for (std::size_t k = 1; k < g.size(); ++k) {
    EXPECT_GT(g.spacing()[k], g.spacing()[k - 1]) << "k=" << k;
  }
  EXPECT_EQ(g.min_spacing(), g.spacing().front());
}

TEST(FrequencyGrid, InteriorSpacingIsHalfTheDistanceBetweenNeighbours) {
  const frequency_grid g(log_view(7, 50.0, 5000.0), 44100.0);
  const auto f = g.points();
  EXPECT_DOUBLE_EQ(g.spacing().front(), f[1] - f[0]);
  EXPECT_DOUBLE_EQ(g.spacing().back(), f[6] - f[5]);
  for (std::size_t k = 1; k + 1 < g.size(); ++k) {
    EXPECT_DOUBLE_EQ(g.spacing()[k], 0.5 * (f[k + 1] - f[k - 1]));
  }
}

// ---------------------------------------------------------------- sanitize

TEST_P(FrequencyGridFs, ValidViewsAreUnchanged) {
  const double fs = GetParam();
  for (const auto& v :
       {lin(1000, 0.0, fs / 2), lin(2, 1000.0, 1020.0),
        log_view(640, 10.0, fs / 2), log_view(300, 100.0, 120.0)}) {
    EXPECT_EQ(dsp::sanitize(v, fs), v);
  }
}

TEST(FrequencySanitize, WidthBelowTwoBecomesTwo) {
  EXPECT_EQ(dsp::sanitize(lin(0, 0.0, 1000.0), 48000.0).width, 2u);
  EXPECT_EQ(dsp::sanitize(lin(1, 0.0, 1000.0), 48000.0).width, 2u);
}

TEST(FrequencySanitize, EndsAreClampedToTheLimitsOfTheAxis) {
  const auto a = dsp::sanitize(lin(100, -50.0, 30000.0), 48000.0);
  EXPECT_EQ(a.low_frequency, 0.0);
  EXPECT_EQ(a.high_frequency, 24000.0);
  const auto b = dsp::sanitize(log_view(100, 1.0, 30000.0), 48000.0);
  EXPECT_EQ(b.low_frequency, dsp::MIN_LOG_FREQUENCY_HZ);
  EXPECT_EQ(b.high_frequency, 24000.0);
}

TEST(FrequencySanitize, NonFiniteEndsTakeTheDefaults) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const double inf = std::numeric_limits<double>::infinity();
  const auto a = dsp::sanitize(lin(100, nan, inf), 48000.0);
  EXPECT_EQ(a.low_frequency, 0.0);
  EXPECT_EQ(a.high_frequency, instruments::DEFAULT_HIGH_FREQUENCY);
  // The default F1 = 0 is below the floor of a logarithmic axis.
  const auto b = dsp::sanitize(log_view(100, -inf, nan), 48000.0);
  EXPECT_EQ(b.low_frequency, dsp::MIN_LOG_FREQUENCY_HZ);
  EXPECT_EQ(b.high_frequency, instruments::DEFAULT_HIGH_FREQUENCY);
}

TEST(FrequencySanitize, NarrowSpanIsWidenedAroundItsCentre) {
  const auto a = dsp::sanitize(lin(100, 995.0, 1005.0), 48000.0);
  EXPECT_DOUBLE_EQ(a.low_frequency, 990.0);
  EXPECT_DOUBLE_EQ(a.high_frequency, 1010.0);
  // Reversed ends: same centre.
  const auto b = dsp::sanitize(lin(100, 1004.0, 996.0), 48000.0);
  EXPECT_DOUBLE_EQ(b.low_frequency, 990.0);
  EXPECT_DOUBLE_EQ(b.high_frequency, 1010.0);
  // Empty span.
  const auto c = dsp::sanitize(lin(100, 500.0, 500.0), 48000.0);
  EXPECT_DOUBLE_EQ(c.low_frequency, 490.0);
  EXPECT_DOUBLE_EQ(c.high_frequency, 510.0);
}

TEST(FrequencySanitize, WidenedSpanIsShiftedInsideTheLimits) {
  const auto low = dsp::sanitize(lin(100, 0.0, 5.0), 48000.0);
  EXPECT_DOUBLE_EQ(low.low_frequency, 0.0);
  EXPECT_DOUBLE_EQ(low.high_frequency, dsp::MIN_VIEW_SPAN_HZ);
  const auto high = dsp::sanitize(lin(100, 23995.0, 24000.0), 48000.0);
  EXPECT_DOUBLE_EQ(high.low_frequency, 24000.0 - dsp::MIN_VIEW_SPAN_HZ);
  EXPECT_DOUBLE_EQ(high.high_frequency, 24000.0);
  const auto log_low = dsp::sanitize(log_view(100, 10.0, 12.0), 48000.0);
  EXPECT_DOUBLE_EQ(log_low.low_frequency, dsp::MIN_LOG_FREQUENCY_HZ);
  EXPECT_DOUBLE_EQ(log_low.high_frequency,
                   dsp::MIN_LOG_FREQUENCY_HZ + dsp::MIN_VIEW_SPAN_HZ);
}

TEST_P(FrequencyGridFs, SanitizedViewsAreAlwaysValid) {
  const double fs = GetParam();
  const double nyquist = fs / 2;
  const std::vector<double> ends{-1e6,    -1.0,          0.0,  5.0,
                                 9.0,     10.0,          15.0, nyquist - 5.0,
                                 nyquist, nyquist + 1.0, 1e9};
  for (auto axis : {frequency_axis::linear, frequency_axis::logarithmic}) {
    for (double f1 : ends) {
      for (double f2 : ends) {
        const auto v = dsp::sanitize({3, f1, f2, axis}, fs);
        const double lowest = axis == frequency_axis::logarithmic
                                  ? dsp::MIN_LOG_FREQUENCY_HZ
                                  : 0.0;
        EXPECT_GE(v.low_frequency, lowest) << f1 << " " << f2;
        EXPECT_LE(v.high_frequency, nyquist) << f1 << " " << f2;
        EXPECT_GE(v.high_frequency - v.low_frequency,
                  dsp::MIN_VIEW_SPAN_HZ * (1 - 1e-12))
            << f1 << " " << f2;
        EXPECT_EQ(dsp::sanitize(v, fs), v) << "not idempotent";
      }
    }
  }
}

TEST(FrequencySanitize, InvalidSampleRateThrows) {
  const auto v = lin(100, 0.0, 1000.0);
  EXPECT_THROW((void)dsp::sanitize(v, std::nan("")), std::invalid_argument);
  EXPECT_THROW((void)dsp::sanitize(v, 0.0), std::invalid_argument);
  EXPECT_THROW((void)dsp::sanitize(v, -48000.0), std::invalid_argument);
  EXPECT_THROW((void)dsp::sanitize(v, 30.0), std::invalid_argument);
}

TEST(FrequencyGrid, GridUsesTheSanitizedView) {
  const frequency_grid g(lin(1, 500.0, 500.0), 48000.0);
  EXPECT_EQ(g.view(), dsp::sanitize(lin(1, 500.0, 500.0), 48000.0));
  EXPECT_EQ(g.size(), 2u);
  EXPECT_DOUBLE_EQ(g.points().front(), 490.0);
  EXPECT_DOUBLE_EQ(g.points().back(), 510.0);
  EXPECT_EQ(g.sample_rate(), 48000.0);
}

}  // namespace
