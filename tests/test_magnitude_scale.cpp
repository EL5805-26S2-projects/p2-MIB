/* Pruebas de la escala vertical del analizador: mapeo a la pantalla en dB
 * y lineal, y autoescala.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), decisiones 2 y 5: la autoescala y la escala de
 * FR-13 se prueban sin Qt.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "app/magnitude_scale.h"

namespace {

using app::autoscale;
using app::magnitude_fraction;
using app::magnitude_scale;
using instruments::spectrum_frame;

/// A frame whose points have magnitudes @p m.
spectrum_frame frame_with(const std::vector<float>& m) {
  spectrum_frame f;
  for (std::size_t k = 0; k < m.size(); ++k) {
    f.points.push_back({100.0 * static_cast<double>(k), m[k], 0.0F});
  }
  return f;
}

TEST(MagnitudeScale, DbScalesAreTheOneTwoFiveSequence) {
  const auto v = app::db_scales().values();
  EXPECT_EQ(std::vector<double>(v.begin(), v.end()),
            (std::vector<double>{1.0, 2.0, 5.0, 10.0, 20.0}));
}

TEST(MagnitudeScale, DecibelsMapTenDivisionsBelowTheReference) {
  const magnitude_scale s{true, -10.0, 10.0, 1.0};
  EXPECT_NEAR(magnitude_fraction(std::pow(10.0, -10.0 / 20.0), s), 1.0, 1e-12);
  EXPECT_NEAR(magnitude_fraction(std::pow(10.0, -60.0 / 20.0), s), 0.5, 1e-12);
  EXPECT_NEAR(magnitude_fraction(std::pow(10.0, -110.0 / 20.0), s), 0.0, 1e-12);
  EXPECT_LT(magnitude_fraction(0.0, s), 0.0) << "zero falls off the screen";
}

TEST(MagnitudeScale, LinearMapsZeroToTheTop) {
  const magnitude_scale s{false, 0.0, 10.0, 0.5};
  EXPECT_DOUBLE_EQ(magnitude_fraction(0.0, s), 0.0);
  EXPECT_DOUBLE_EQ(magnitude_fraction(0.25, s), 0.5);
  EXPECT_DOUBLE_EQ(magnitude_fraction(0.5, s), 1.0);
}

TEST(MagnitudeScale, AutoscaleInDecibels) {
  // Peak 0.5 FS (-6.02 dBFS), floor 1e-4 (-80 dBFS): reference -5 dB,
  // 75 dB in 10 divisions -> 10 dB/div.
  std::vector<float> m(101, 1e-4F);
  m[50] = 0.5F;
  const auto s = autoscale({}, frame_with(m));
  EXPECT_TRUE(s.decibels);
  EXPECT_DOUBLE_EQ(s.reference_db, -5.0);
  EXPECT_DOUBLE_EQ(s.db_per_division, 10.0);
  EXPECT_GT(magnitude_fraction(0.5, s), 0.9);
  EXPECT_GE(magnitude_fraction(1e-4, s), 0.0);
}

TEST(MagnitudeScale, AutoscaleKeepsAMarginAboveAPeakOnAStep) {
  // Peak exactly at -20 dBFS: the reference goes to -15, not -20.
  std::vector<float> m(11, 1e-3F);
  m[5] = 0.1F;
  EXPECT_DOUBLE_EQ(autoscale({}, frame_with(m)).reference_db, -15.0);
}

TEST(MagnitudeScale, AutoscaleSpansAtMostTwentyDbPerDivision) {
  std::vector<float> m(11, 1e-12F);
  m[5] = 1.0F;
  EXPECT_DOUBLE_EQ(autoscale({}, frame_with(m)).db_per_division, 20.0);
  // A flat frame: 1 dB/div, the finest.
  EXPECT_DOUBLE_EQ(
      autoscale({}, frame_with(std::vector<float>(11, 0.3F))).db_per_division,
      1.0);
}

TEST(MagnitudeScale, AutoscaleInLinearScale) {
  magnitude_scale current;
  current.decibels = false;
  const auto s = autoscale(current, frame_with({0.01F, 0.3F, 0.02F}));
  EXPECT_FALSE(s.decibels);
  EXPECT_DOUBLE_EQ(s.linear_top, 0.5);
  EXPECT_DOUBLE_EQ(s.reference_db, current.reference_db) << "dB untouched";
}

TEST(MagnitudeScale, AutoscaleCountsBothSpectra) {
  auto f = frame_with({0.01F, 0.02F, 0.01F});
  f.output_points = frame_with({0.01F, 0.8F, 0.01F}).points;
  magnitude_scale current;
  current.decibels = false;
  EXPECT_DOUBLE_EQ(autoscale(current, f).linear_top, 1.0);
}

TEST(MagnitudeScale, AutoscaleWithoutSignalKeepsTheScale) {
  const magnitude_scale current{true, -30.0, 5.0, 2.0};
  EXPECT_EQ(autoscale(current, spectrum_frame{}), current);
  EXPECT_EQ(autoscale(current, frame_with({0.0F, 0.0F})), current);
}

}  // namespace
