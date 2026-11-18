/* Pruebas del plan de evaluación del método híbrido: cada celda recibe al
 * menos un punto de la rejilla fina y solo los suyos, las celdas angostas
 * quedan cubiertas por tramos de chirp-z y las vistas del estudio generan
 * los tramos esperados.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25. Verificar la garantía que permite al estimador no
 * interpolar en celdas vacías, y la agrupación por grupos contiguos
 * (decisión 4).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

#include "dsp/evaluation_plan.h"
#include "dsp/fft_size.h"
#include "dsp/frequency_grid.h"

namespace {

using dsp::evaluation_plan;
using dsp::frequency_grid;
using dsp::frequency_view;
using instruments::frequency_axis;

/// Plan of @p view at @p fs for a window of @p n samples, with the FFT
/// length the estimator uses (Z = 4).
evaluation_plan plan_for(const frequency_grid& grid, std::size_t n) {
  return evaluation_plan{grid, dsp::real_fft_size(4 * n)};
}

/// Checks every structural promise of the plan on @p grid.
void expect_consistent(const frequency_grid& grid,
                       const evaluation_plan& plan) {
  const auto edges = grid.edges();
  const auto f = plan.frequencies();
  const auto offsets = plan.cell_offsets();
  const double bin_width =
      grid.sample_rate() / static_cast<double>(plan.fft_length());

  ASSERT_EQ(offsets.size(), grid.size() + 1);
  EXPECT_EQ(offsets.front(), 0U);
  EXPECT_EQ(offsets.back(), plan.size());
  EXPECT_TRUE(std::is_sorted(f.begin(), f.end()));

  std::vector<std::size_t> raw(plan.source().begin(), plan.source().end());
  std::sort(raw.begin(), raw.end());
  std::vector<std::size_t> expected(raw.size());
  std::iota(expected.begin(), expected.end(), std::size_t{0});
  EXPECT_EQ(raw, expected) << "source() must be a permutation";

  for (std::size_t k = 0; k < grid.size(); ++k) {
    ASSERT_LT(offsets[k], offsets[k + 1]) << "empty cell " << k;
    const bool last = k + 1 == grid.size();
    for (std::size_t i = offsets[k]; i < offsets[k + 1]; ++i) {
      ASSERT_GE(f[i], edges[k]) << "cell " << k;
      if (last) {
        ASSERT_LE(f[i], edges[k + 1]) << "cell " << k;
      } else {
        ASSERT_LT(f[i], edges[k + 1]) << "cell " << k;
      }
    }
    // A cell narrower than a bin lies inside a chirp-z segment whose step
    // is smaller than the cell.
    const double width = edges[k + 1] - edges[k];
    if (width < bin_width) {
      const auto segments = plan.segments();
      const bool covered = std::any_of(
          segments.begin(), segments.end(), [&](const dsp::chirp_segment& s) {
            const double end =
                s.start + s.step * static_cast<double>(s.points - 1);
            return s.start <= edges[k] && edges[k + 1] <= end * (1 + 1e-12) &&
                   s.step < width;
          });
      EXPECT_TRUE(covered) << "narrow cell " << k << " not covered";
    }
  }
  if (!plan.uses_fft()) {
    EXPECT_EQ(plan.bin_count(), 0U);
  }
}

TEST(EvaluationPlan, RejectsAnInvalidFftLength) {
  const frequency_grid grid{{}, 48000.0};
  EXPECT_THROW(evaluation_plan(grid, 0), std::invalid_argument);
  EXPECT_THROW(evaluation_plan(grid, 1), std::invalid_argument);
  EXPECT_THROW(evaluation_plan(grid, 1001), std::invalid_argument);
}

TEST(EvaluationPlan, LinearViewWiderThanABinUsesOnlyTheFft) {
  // Cells of 20 Hz, bins of 48000 / 19200 = 2.5 Hz.
  const frequency_grid grid{{1001, 0.0, 20000.0, frequency_axis::linear},
                            48000.0};
  const auto plan = plan_for(grid, 4800);
  ASSERT_EQ(plan.fft_length(), 19200U);
  EXPECT_TRUE(plan.uses_fft());
  EXPECT_TRUE(plan.segments().empty());
  // Bins in [0, 20010] Hz: 0 ... 8004.
  EXPECT_EQ(plan.first_bin(), 0U);
  EXPECT_EQ(plan.bin_count(), 8005U);
  expect_consistent(grid, plan);
}

TEST(EvaluationPlan, ViewNarrowerThanABinUsesOneSegmentAndNoFft) {
  // Cells of 0.02 Hz, bins of 48000 / 336000 = 0.143 Hz.
  const frequency_grid grid{{1001, 990.0, 1010.0, frequency_axis::linear},
                            48000.0};
  const auto plan = plan_for(grid, 84000);
  EXPECT_FALSE(plan.uses_fft());
  ASSERT_EQ(plan.segments().size(), 1U);
  EXPECT_LT(plan.segments()[0].step, 0.02);
  EXPECT_EQ(plan.size(), plan.segments()[0].points);
  expect_consistent(grid, plan);
}

TEST(EvaluationPlan, LogarithmicViewOfTheStudyHasOneSegment) {
  // The worst view of #25, decision 4: log 10 Hz - F_s/2, P = 2000,
  // 96 kHz, T = 1.75 s.  The duplication rule gave two segments.
  const frequency_grid grid{{2000, 10.0, 48000.0, frequency_axis::logarithmic},
                            96000.0};
  const auto plan = plan_for(grid, 168000);
  EXPECT_TRUE(plan.uses_fft());
  ASSERT_EQ(plan.segments().size(), 1U);
  EXPECT_DOUBLE_EQ(plan.segments()[0].start, grid.edges()[0]);
  expect_consistent(grid, plan);
}

TEST(EvaluationPlan, EveryCellHoldsItsOwnPointsInRandomViews) {
  std::mt19937 rng{2512};
  std::uniform_real_distribution<double> unit{0.0, 1.0};
  std::uniform_int_distribution<std::size_t> width{2, 3000};
  std::uniform_int_distribution<std::size_t> length{3, 100000};
  const double rates[] = {44100.0, 48000.0, 96000.0};
  for (int trial = 0; trial < 200; ++trial) {
    const double fs = rates[trial % 3];
    const bool log = trial % 2 == 1;
    // Ends spread over the axis on its own scale, so narrow views appear.
    const double a = unit(rng);
    const double b = a + (1.0 - a) * unit(rng) * unit(rng);
    const double nyquist = fs / 2.0;
    const double f1 = log ? 10.0 * std::pow(nyquist / 10.0, a) : a * nyquist;
    const double f2 = log ? 10.0 * std::pow(nyquist / 10.0, b) : b * nyquist;
    const frequency_grid grid{
        {width(rng), f1, f2,
         log ? frequency_axis::logarithmic : frequency_axis::linear},
        fs};
    const auto plan = plan_for(grid, length(rng));
    SCOPED_TRACE(testing::Message()
                 << "trial " << trial << ": P=" << grid.size() << " "
                 << grid.view().low_frequency << "-"
                 << grid.view().high_frequency
                 << " Hz, L=" << plan.fft_length());
    expect_consistent(grid, plan);
    if (testing::Test::HasFailure()) {
      return;
    }
  }
}

}  // namespace
