/* Pruebas de los datos de las gráficas 1 a 3 del informe.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54 y #55. Plan de pruebas acordado con Isaac: ΔFr de cada
 * vista, filas iguales al cuadro del analizador, caída de NFR-9, barrido
 * de cinco intervalos del eje, independencia de cada tono, error dentro de
 * NFR-10, H teórica igual a equalizer_design, H medida dentro de NFR-14 y
 * datos reproducibles con la misma semilla.
 */

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "dsp/equalizer_design.h"
#include "dsp/trigger_phase.h"
#include "report/spectrum_analyzer_figures.h"
#include "spectrum_test_support.h"

namespace {

using instruments::frequency_axis;
using report::figure_view;

constexpr double FS = 48000.0;
constexpr std::size_t P = 1000;
constexpr std::array<std::array<double, 2>, 3> VIEWS{{
    {990.0, 1010.0},
    {1000.0, 3000.0},
    {0.0, FS / 2.0},
}};
constexpr std::array<float, dsp::EQ_NUM_BANDS> NON_FLAT{
    6.0F, -6.0F, 12.0F, -12.0F, 6.0F, -6.0F, 12.0F, -12.0F, 6.0F, -6.0F};
constexpr std::array<float, dsp::EQ_NUM_BANDS> FLAT{};
constexpr unsigned SEED = 21;

figure_view linear(double low, double high) {
  return {FS, P, low, high, frequency_axis::linear};
}

figure_view response_view() {
  return {FS, P, 20.0, FS / 2.0, frequency_axis::logarithmic};
}

/// The figures are computed once: H needs 5 s of noise per call.
class SpectrumAnalyzerFigures : public ::testing::Test {
 protected:
  static void SetUpTestSuite() {
    for (const auto& [low, high] : VIEWS) {
      pairs_.push_back(report::tone_pair(linear(low, high)));
    }
    sweep_ = report::amplitude_sweep(linear(1000.0, 3000.0), 499, 5, 20);
    non_flat_ =
        report::equalizer_response(response_view(), NON_FLAT, 5.0, SEED);
    flat_ = report::equalizer_response(response_view(), FLAT, 5.0, SEED);
  }

  static inline std::vector<report::tone_pair_figure> pairs_;
  static inline report::amplitude_sweep_figure sweep_;
  static inline std::vector<report::response_row> non_flat_;
  static inline std::vector<report::response_row> flat_;
};

// 1. ΔFr = max(4 δ, 2 Hz) with δ = (F2 - F1) / (P - 1) on a linear axis.
TEST_F(SpectrumAnalyzerFigures, ResolutionIsFourSpacingsOrTwoHertz) {
  for (std::size_t i = 0; i < VIEWS.size(); ++i) {
    const auto& [low, high] = VIEWS[i];
    const double spacing = (high - low) / static_cast<double>(P - 1);
    const double expected = std::max(4.0 * spacing, 2.0);
    EXPECT_NEAR(pairs_[i].resolution_hz, expected, 1e-9 * expected) << i;
    EXPECT_NEAR(pairs_[i].second_hz - pairs_[i].first_hz, expected,
                1e-9 * expected);
  }
  EXPECT_DOUBLE_EQ(pairs_[0].resolution_hz, 2.0);  // the 20 Hz view
}

/// The frame of graph 1 for view @p low - @p high, computed here with the
/// helpers of the acceptance tests instead of report::tone_pair().
instruments::spectrum_frame frame_of_pair(double low, double high,
                                          const report::tone_pair_figure& f) {
  const auto s = spectrum_test::view(P, low, high);
  const auto t = spectrum_test::timing_of(s, FS);
  const auto x =
      spectrum_test::tones({{report::TONE_PAIR_AMPLITUDE, f.first_hz},
                            {report::TONE_PAIR_AMPLITUDE, f.second_hz}},
                           FS, 0, t.window_length + t.hop_length);
  auto analyzer = spectrum_test::make(FS, s);
  analyzer->push(x, x);
  instruments::spectrum_frame frame;
  EXPECT_TRUE(analyzer->render(frame));
  return frame;
}

void expect_rows_are_frame(const report::tone_pair_figure& f,
                           const instruments::spectrum_frame& frame) {
  ASSERT_EQ(f.rows.size(), P);
  ASSERT_EQ(frame.points.size(), P);
  for (std::size_t k = 0; k < P; ++k) {
    EXPECT_EQ(f.rows[k].frequency, frame.points[k].frequency);
    EXPECT_EQ(f.rows[k].magnitude_db,
              spectrum_test::db(frame.points[k].magnitude));
  }
}

// 2. The rows are the frame that the analyzer of the factory renders.
TEST_F(SpectrumAnalyzerFigures, RowsAreTheFrameOfTheAnalyzer) {
  for (std::size_t i = 0; i < VIEWS.size(); ++i) {
    const auto& [low, high] = VIEWS[i];
    expect_rows_are_frame(pairs_[i], frame_of_pair(low, high, pairs_[i]));
    EXPECT_DOUBLE_EQ(pairs_[i].rows.front().frequency, low);
    EXPECT_DOUBLE_EQ(pairs_[i].rows.back().frequency, high);
  }
}

/// Largest value of @p f within @p reach of @p frequency.
double peak_near(const report::tone_pair_figure& f, double frequency,
                 double reach) {
  double peak = -std::numeric_limits<double>::infinity();
  for (const auto& r : f.rows) {
    if (std::abs(r.frequency - frequency) <= reach) {
      peak = std::max(peak, r.magnitude_db);
    }
  }
  return peak;
}

/// Drop computed from the rows by another route: the largest value within
/// 1.5 spacings of each tone and the smallest between the two tones.
double dip_from_rows(const report::tone_pair_figure& f, double spacing) {
  double valley = std::numeric_limits<double>::infinity();
  for (const auto& r : f.rows) {
    if (r.frequency > f.first_hz && r.frequency < f.second_hz) {
      valley = std::min(valley, r.magnitude_db);
    }
  }
  return std::min(peak_near(f, f.first_hz, 1.5 * spacing),
                  peak_near(f, f.second_hz, 1.5 * spacing)) -
         valley;
}

void expect_zoom_holds_tones(const report::tone_pair_figure& f, double low,
                             double high) {
  EXPECT_GE(f.zoom_low, low);
  EXPECT_LE(f.zoom_high, high);
  EXPECT_LT(f.zoom_low, f.first_hz);
  EXPECT_GT(f.zoom_high, f.second_hz);
}

// 3. Two maxima with a dip of at least 3 dB (NFR-9), as the rows show it,
//    and a zoom inside the view that contains both tones.
TEST_F(SpectrumAnalyzerFigures, DipOfAtLeastThreeDecibels) {
  for (std::size_t i = 0; i < VIEWS.size(); ++i) {
    const auto& [low, high] = VIEWS[i];
    const double spacing = (high - low) / static_cast<double>(P - 1);
    EXPECT_GE(pairs_[i].dip_db, 3.0) << i;
    EXPECT_NEAR(pairs_[i].dip_db, dip_from_rows(pairs_[i], spacing), 1e-9) << i;
    expect_zoom_holds_tones(pairs_[i], low, high);
  }
}

void expect_uniform_steps(const std::vector<report::amplitude_row>& rows) {
  const double step = rows[1].frequency - rows[0].frequency;
  for (std::size_t i = 1; i < rows.size(); ++i) {
    EXPECT_NEAR(rows[i].frequency - rows[i - 1].frequency, step, 1e-9);
  }
}

// 4. The sweep crosses five consecutive intervals of the axis in uniform
//    steps, from one point to the fifth after it.
TEST_F(SpectrumAnalyzerFigures, SweepCoversFiveIntervalsOfTheAxis) {
  const auto grid =
      spectrum_test::grid_of(spectrum_test::view(P, 1000.0, 3000.0), FS);
  ASSERT_EQ(sweep_.axis_points.size(), 6U);
  for (std::size_t k = 0; k < 6; ++k) {
    EXPECT_EQ(sweep_.axis_points[k], grid.points()[499 + k]);
  }
  ASSERT_EQ(sweep_.rows.size(), (5U * 20U) + 1U);
  EXPECT_DOUBLE_EQ(sweep_.rows.front().frequency, sweep_.axis_points.front());
  EXPECT_DOUBLE_EQ(sweep_.rows.back().frequency, sweep_.axis_points.back());
  expect_uniform_steps(sweep_.rows);
}

// 5. Each tone is measured with a fresh analyzer: alone it gives the same
//    error as inside the sweep.
TEST_F(SpectrumAnalyzerFigures, EachToneIsIndependentOfTheSweep) {
  for (const std::size_t i : {0U, 37U, 100U}) {
    EXPECT_EQ(report::amplitude_error_db(linear(1000.0, 3000.0),
                                         sweep_.rows[i].frequency,
                                         report::SWEEP_AMPLITUDE),
              sweep_.rows[i].error_db)
        << i;
  }
}

// 6. NFR-10 over the whole sweep.
TEST_F(SpectrumAnalyzerFigures, SweepWithinHalfDecibel) {
  for (const auto& r : sweep_.rows) {
    EXPECT_LE(std::abs(r.error_db), 0.5) << r.frequency;
  }
}

// 7. The theoretical columns are equalizer_design::response() itself.
TEST_F(SpectrumAnalyzerFigures, TheoryIsTheEqualizerDesign) {
  std::vector<double> f;
  f.reserve(non_flat_.size());
  for (const auto& r : non_flat_) {
    f.push_back(r.frequency);
  }
  std::vector<std::complex<double>> h(f.size());
  dsp::equalizer_design::response(NON_FLAT, FS, f, h);
  ASSERT_EQ(non_flat_.size(), P);
  for (std::size_t k = 0; k < f.size(); ++k) {
    EXPECT_EQ(non_flat_[k].theory_db, spectrum_test::db(std::abs(h[k])));
    EXPECT_EQ(non_flat_[k].theory_degrees,
              std::arg(h[k]) * 180.0 / std::numbers::pi);
  }
}

// 8. With every band at 0 dB the measured H is 0 dB and 0 degrees within
//    NFR-14, from 50 Hz to 0.45 F_s.
TEST_F(SpectrumAnalyzerFigures, FlatGainsMeasureUnity) {
  for (const auto& r : flat_) {
    if (r.frequency < 50.0 || r.frequency > 0.45 * FS) {
      continue;
    }
    EXPECT_LE(std::abs(r.measured_db), 0.5) << r.frequency;
    EXPECT_LE(std::abs(r.measured_degrees), 5.0) << r.frequency;
  }
}

// 9. The non-flat H follows the theory within NFR-14 from 100 Hz (below,
//    the 31.5 Hz band rings longer than the 10 ms NFR-14 assumes).
TEST_F(SpectrumAnalyzerFigures, NonFlatFollowsTheTheoryFrom100Hz) {
  for (const auto& r : non_flat_) {
    if (r.frequency < 100.0 || r.frequency > 0.45 * FS || r.theory_db < -20.0) {
      continue;
    }
    EXPECT_LE(std::abs(r.measured_db - r.theory_db), 0.5) << r.frequency;
    EXPECT_LE(
        std::abs(dsp::wrap_degrees(r.measured_degrees - r.theory_degrees)), 5.0)
        << r.frequency;
  }
}

// 10. The same seed gives the same data.
TEST_F(SpectrumAnalyzerFigures, SameSeedSameRows) {
  const auto again =
      report::equalizer_response(response_view(), NON_FLAT, 5.0, SEED);
  ASSERT_EQ(again.size(), non_flat_.size());
  for (std::size_t k = 0; k < again.size(); ++k) {
    EXPECT_EQ(again[k].measured_db, non_flat_[k].measured_db);
    EXPECT_EQ(again[k].measured_degrees, non_flat_[k].measured_degrees);
  }
}

TEST(SpectrumAnalyzerFiguresArguments, InvalidRequestsThrow) {
  EXPECT_THROW(static_cast<void>(report::tone_pair(
                   {FS, P, 100.0, 1000.0, frequency_axis::logarithmic})),
               std::invalid_argument);
  EXPECT_THROW(static_cast<void>(report::amplitude_sweep(linear(1000.0, 3000.0),
                                                         P - 3, 5, 20)),
               std::invalid_argument);
}

}  // namespace
