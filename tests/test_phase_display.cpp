/* Pruebas de las reglas de despliegue de la fase y de las unidades de
 * magnitud: altura de cada ángulo, cuándo se muestra la fase, tramos de la
 * curva (blanqueo y saltos de ±180°) y unidades de X, Y y H.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04): plan de pruebas acordado antes de implementar.
 *
 * Modificación: rango de la fase bajo el pico de cada curva.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: blanqueo relativo al pico con rangos de 20 a 80 dB.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "app/magnitude_scale.h"
#include "app/phase_display.h"
#include "instruments/spectrum_analyzer.h"

namespace {

using app::phase_run;
using instruments::spectrum_frame;
using instruments::spectrum_point;
using instruments::spectrum_quantity;

/// dB scale from 0 dBFS down to -100 dBFS (10 dB/div).
app::magnitude_scale db_scale() {
  app::magnitude_scale s;
  s.decibels = true;
  s.reference_db = 0.0;
  s.db_per_division = 10.0;
  return s;
}

std::vector<phase_run> runs_of(const std::vector<spectrum_point>& points,
                               double range_db = app::DEFAULT_PHASE_RANGE_DB) {
  std::vector<phase_run> runs;
  app::phase_runs(points, db_scale(), range_db, runs);
  return runs;
}

/// Points drawn, adding the lengths of the runs.
std::size_t drawn(const std::vector<phase_run>& runs) {
  std::size_t n = 0;
  for (const phase_run& r : runs) {
    n += r.last - r.first;
  }
  return n;
}

TEST(PhaseDisplay, FractionOfTheAngle) {
  EXPECT_DOUBLE_EQ(app::phase_fraction(-180.0), 0.0);
  EXPECT_DOUBLE_EQ(app::phase_fraction(0.0), 0.5);
  EXPECT_DOUBLE_EQ(app::phase_fraction(180.0), 1.0);
  EXPECT_DOUBLE_EQ(app::phase_fraction(90.0), 0.75);
  EXPECT_DOUBLE_EQ(app::phase_fraction(app::DEGREES_PER_DIVISION - 180.0),
                   1.0 / app::PHASE_DIVISIONS);
}

TEST(PhaseDisplay, PhaseOfXAndYNeedsTheTrigger) {
  spectrum_frame frame;
  frame.phase_valid = false;
  EXPECT_FALSE(app::phase_shown(&frame, spectrum_quantity::input));
  EXPECT_FALSE(app::phase_shown(&frame, spectrum_quantity::output));
  EXPECT_FALSE(app::phase_shown(&frame, spectrum_quantity::both));
  frame.phase_valid = true;
  EXPECT_TRUE(app::phase_shown(&frame, spectrum_quantity::input));
  EXPECT_TRUE(app::phase_shown(&frame, spectrum_quantity::both));
}

TEST(PhaseDisplay, PhaseOfHIsAlwaysShown) {
  spectrum_frame frame;
  frame.phase_valid = false;
  EXPECT_TRUE(app::phase_shown(&frame, spectrum_quantity::response));
}

TEST(PhaseDisplay, NoFrameNoPhase) {
  EXPECT_FALSE(app::phase_shown(nullptr, spectrum_quantity::response));
  EXPECT_FALSE(app::phase_shown(nullptr, spectrum_quantity::input));
}

TEST(PhaseDisplay, OneRunForASmoothCurve) {
  const std::vector<spectrum_point> points{
      {100.0, 0.5F, -10.0F}, {200.0, 0.5F, -20.0F}, {300.0, 0.5F, -30.0F}};
  const auto runs = runs_of(points);
  ASSERT_EQ(runs.size(), 1U);
  EXPECT_EQ(runs[0].first, 0U);
  EXPECT_EQ(runs[0].last, 3U);
}

TEST(PhaseDisplay, WrapStartsANewRun) {
  // 170 -> -170 is a step of 20 degrees through 180, not of 340.
  const std::vector<spectrum_point> points{{100.0, 0.5F, 150.0F},
                                           {200.0, 0.5F, 170.0F},
                                           {300.0, 0.5F, -170.0F},
                                           {400.0, 0.5F, -150.0F}};
  const auto runs = runs_of(points);
  ASSERT_EQ(runs.size(), 2U);
  EXPECT_EQ(runs[0].first, 0U);
  EXPECT_EQ(runs[0].last, 2U);
  EXPECT_EQ(runs[1].first, 2U);
  EXPECT_EQ(runs[1].last, 4U);
}

TEST(PhaseDisplay, PointsBelowTheMagnitudeScaleAreBlanked) {
  // The bottom edge is -100 dBFS: 1e-6 FS (-120 dBFS) and 0 are blanked.
  const std::vector<spectrum_point> points{{100.0, 0.5F, 10.0F},
                                           {200.0, 1e-6F, 20.0F},
                                           {300.0, 0.5F, 30.0F},
                                           {400.0, 0.5F, 40.0F},
                                           {500.0, 0.0F, 50.0F}};
  const auto runs = runs_of(points);
  ASSERT_EQ(runs.size(), 2U);
  EXPECT_EQ(runs[0].first, 0U);
  EXPECT_EQ(runs[0].last, 1U) << "a single point is a run of its own";
  EXPECT_EQ(runs[1].first, 2U);
  EXPECT_EQ(runs[1].last, 4U);
}

TEST(PhaseDisplay, AllBlankedGivesNoRun) {
  const std::vector<spectrum_point> points{{100.0, 0.0F, 10.0F},
                                           {200.0, 1e-9F, 20.0F}};
  EXPECT_TRUE(runs_of(points).empty());
  EXPECT_TRUE(runs_of({}).empty());
}

TEST(PhaseDisplay, LinearScaleBlanksOnlyZero) {
  app::magnitude_scale linear;
  linear.decibels = false;
  linear.linear_top = 1.0;
  const std::vector<spectrum_point> points{
      {100.0, 1e-9F, 10.0F}, {200.0, 0.0F, 20.0F}, {300.0, 0.5F, 30.0F}};
  std::vector<phase_run> runs;
  // A range wide enough that only the scale blanks.
  app::phase_runs(points, linear, 400.0, runs);
  ASSERT_EQ(runs.size(), 2U);
  EXPECT_EQ(runs[0].last, 1U);
  EXPECT_EQ(runs[1].first, 2U);
}

TEST(PhaseDisplay, UnitsOfTheMagnitude) {
  EXPECT_EQ(app::magnitude_unit(true, spectrum_quantity::input), "dBFS");
  EXPECT_EQ(app::magnitude_unit(false, spectrum_quantity::both), "FS");
  EXPECT_EQ(app::magnitude_unit(true, spectrum_quantity::response), "dB");
  EXPECT_EQ(app::magnitude_unit(false, spectrum_quantity::response), "×");
}

TEST(PhaseDisplay, RangeBelowThePeak) {
  // The peak and points 10, 30, 50 and 70 dB below it.
  const std::vector<spectrum_point> points{{100.0, 0.5F, 0.0F},
                                           {200.0, 0.158F, 0.0F},
                                           {300.0, 0.0158F, 0.0F},
                                           {400.0, 0.00158F, 0.0F},
                                           {500.0, 0.000158F, 0.0F}};
  EXPECT_EQ(drawn(runs_of(points, 20.0)), 2U);
  EXPECT_EQ(drawn(runs_of(points, 40.0)), 3U);
  EXPECT_EQ(drawn(runs_of(points, 60.0)), 4U);
  EXPECT_EQ(drawn(runs_of(points, 80.0)), 5U);
}

TEST(PhaseDisplay, RangeIsRelativeToEachCurve) {
  // A tone with noise 60 dB below: with the default range only the tone.
  std::vector<spectrum_point> points(9, {0.0, 0.0001F, 30.0F});
  points[4].magnitude = 0.1F;
  for (std::size_t k = 0; k < points.size(); ++k) {
    points[k].frequency = 100.0 * static_cast<double>(k + 1);
  }
  const auto runs = runs_of(points);
  ASSERT_EQ(runs.size(), 1U);
  EXPECT_EQ(runs[0].first, 4U);
  EXPECT_EQ(runs[0].last, 5U);
  // The same curve 40 dB quieter blanks the same points.
  for (auto& p : points) {
    p.magnitude *= 0.01F;
  }
  EXPECT_EQ(drawn(runs_of(points)), 1U);
}

TEST(PhaseDisplay, DefaultRangeIsOneOfTheOffered) {
  EXPECT_DOUBLE_EQ(app::DEFAULT_PHASE_RANGE_DB, 40.0);
  EXPECT_NE(std::find(app::PHASE_RANGES_DB.begin(), app::PHASE_RANGES_DB.end(),
                      app::DEFAULT_PHASE_RANGE_DB),
            app::PHASE_RANGES_DB.end());
}

}  // namespace
