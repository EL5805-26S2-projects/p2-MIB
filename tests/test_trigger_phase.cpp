/* Pruebas de la fase referida al instante de disparo: senoidal en un punto
 * fino y entre dos, convención coseno, parte fraccionaria del disparo,
 * frecuencia refinada y envolvente a (-180°, 180°].
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02): plan de pruebas acordado antes de implementar,
 * incluido el caso que muestra por qué no basta corregir desde el inicio
 * de la ventana.
 *
 * Modificación: fase de los flancos del lóbulo principal y máximo local.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: los puntos del lóbulo principal de un tono deben dar la fase
 * del tono, no solo su pico.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

#include "dsp/cell_peaks.h"
#include "dsp/frequency_grid.h"
#include "dsp/spectrum_estimator.h"
#include "dsp/trigger_phase.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace {

using cf = std::complex<float>;

constexpr double FS = 48000.0;
constexpr double PI = std::numbers::pi;

/// Distance between two angles in degrees, in [0, 180].
double angle_error(double a, double b) {
  return std::abs(dsp::wrap_degrees(a - b));
}

/// The estimator of a narrow linear view around 1 kHz, as the analyzer
/// builds it, and the phase at the peak of a windowed sinusoid.
class trigger_phase_test : public testing::Test {
 protected:
  trigger_phase_test()
      : grid_{view(), FS},
        n_{instruments::spectrum_analyzer_policy::timing_for(grid_)
               .window_length},
        estimator_{grid_, n_},
        fine_(estimator_.plan().size()),
        cells_(grid_.size()),
        peaks_(grid_.size()),
        phases_(grid_.size()) {}

  static dsp::frequency_view view() {
    dsp::frequency_view v;
    v.width = 200;
    v.low_frequency = 900.0;
    v.high_frequency = 1100.0;
    return v;
  }

  /// Phase given by trigger_phases() at the strongest point for
  /// x(t) = cos(2 pi f (t - p) / F_s + theta), with the window starting
  /// at sample first and the trigger at p = first + offset.
  double phase_at_peak(double f, double theta_deg, double offset) {
    analyze(f, theta_deg, offset);
    dsp::trigger_phases(fine_, estimator_.plan().frequencies(), peaks_,
                        {FS, n_, offset}, phases_);
    return phases_[strongest()];
  }

  /// The same, corrected only from the first sample of the window to the
  /// trigger with the frequency of the fine point (the naive method).
  double naive_phase_at_peak(double f, double theta_deg, double offset) {
    analyze(f, theta_deg, offset);
    const std::size_t i = peaks_[strongest()];
    const double omega = 2.0 * PI * estimator_.plan().frequencies()[i] / FS;
    const double radians =
        std::arg(std::complex<double>(fine_[i])) + (omega * offset);
    return dsp::wrap_degrees(radians * 180.0 / PI);
  }

  [[nodiscard]] std::span<const double> fine_frequencies() const {
    return estimator_.plan().frequencies();
  }

  [[nodiscard]] std::span<const cf> fine() const {
    return fine_;
  }

  /// Computes the fine grid and the peaks for one window.
  void analyze(double f, double theta_deg, double offset) {
    constexpr double first = 1000.0;
    const double p = first + offset;
    std::vector<float> x(n_);
    for (std::size_t n = 0; n < n_; ++n) {
      const double t = first + static_cast<double>(n);
      x[n] = static_cast<float>(
          std::cos((2.0 * PI * f * (t - p) / FS) + (theta_deg * PI / 180.0)));
    }
    estimator_.compute(x, fine_);
    dsp::cell_peaks(fine_, estimator_.plan().cell_offsets(), cells_, peaks_);
  }

 private:
  [[nodiscard]] std::size_t strongest() const {
    std::size_t best = 0;
    for (std::size_t k = 1; k < cells_.size(); ++k) {
      if (std::abs(cells_[k]) > std::abs(cells_[best])) {
        best = k;
      }
    }
    return best;
  }

  dsp::frequency_grid grid_;
  std::size_t n_;
  dsp::spectrum_estimator estimator_;
  std::vector<cf> fine_;
  std::vector<cf> cells_;
  std::vector<std::size_t> peaks_;
  std::vector<float> phases_;
};

TEST_F(trigger_phase_test, SinusoidOnAFinePoint) {
  const auto f = fine_frequencies();
  const double on_point = f[f.size() / 2];
  EXPECT_LT(angle_error(phase_at_peak(on_point, 30.0, -0.5), 30.0), 0.1);
}

// Halfway between fine points the frequency of the point is wrong by half
// a step; the naive correction multiplies that by the half window.
TEST_F(trigger_phase_test, SinusoidBetweenFinePoints) {
  const auto f = fine_frequencies();
  const std::size_t i = f.size() / 2;
  const double halfway = 0.5 * (f[i] + f[i + 1]);
  EXPECT_LT(angle_error(phase_at_peak(halfway, 30.0, -0.5), 30.0), 1.0);
  EXPECT_GT(angle_error(naive_phase_at_peak(halfway, 30.0, -0.5), 30.0), 10.0)
      << "the naive correction should fail here";
}

TEST_F(trigger_phase_test, PhaseIsThatOfTheCosine) {
  const double f = 1001.3;
  EXPECT_LT(angle_error(phase_at_peak(f, 0.0, -0.3), 0.0), 1.0);
  // sin(x) = cos(x - 90 degrees).
  EXPECT_LT(angle_error(phase_at_peak(f, -90.0, -0.3), -90.0), 1.0);
}

TEST_F(trigger_phase_test, FractionalTriggerPosition) {
  const double f = 987.65;
  for (const double offset : {-0.1, -0.5, -0.9}) {
    SCOPED_TRACE(testing::Message() << "offset " << offset);
    EXPECT_LT(angle_error(phase_at_peak(f, 120.0, offset), 120.0), 1.0);
  }
}

TEST_F(trigger_phase_test, RefinedFrequencyFindsTheSinusoid) {
  const auto f = fine_frequencies();
  const std::size_t i = f.size() / 2;
  const double step = f[i + 1] - f[i];
  const double target = f[i] + (0.3 * step);
  analyze(target, 0.0, -0.5);
  std::size_t peak = 0;
  for (std::size_t k = 1; k < fine().size(); ++k) {
    if (std::abs(fine()[k]) > std::abs(fine()[peak])) {
      peak = k;
    }
  }
  EXPECT_NEAR(dsp::refined_frequency(fine(), f, peak), target, 0.02 * step);
}

TEST(TriggerPhase, RefinedFrequencyAtTheEndsIsThePoint) {
  const std::vector<cf> values{{1, 0}, {2, 0}, {1, 0}};
  const std::vector<double> f{10.0, 20.0, 30.0};
  EXPECT_DOUBLE_EQ(dsp::refined_frequency(values, f, 0), 10.0);
  EXPECT_DOUBLE_EQ(dsp::refined_frequency(values, f, 2), 30.0);
  EXPECT_DOUBLE_EQ(dsp::refined_frequency(values, f, 1), 20.0);
}

TEST(TriggerPhase, RefinedFrequencyNeedsAPeak) {
  // Increasing magnitudes: the parabola is not concave at the middle.
  const std::vector<cf> values{{1, 0}, {2, 0}, {4, 0}};
  const std::vector<double> f{10.0, 20.0, 30.0};
  EXPECT_DOUBLE_EQ(dsp::refined_frequency(values, f, 1), 20.0);
}

TEST(TriggerPhase, WrapsToTheHalfOpenInterval) {
  EXPECT_DOUBLE_EQ(dsp::wrap_degrees(-180.0), 180.0);
  EXPECT_DOUBLE_EQ(dsp::wrap_degrees(180.0), 180.0);
  EXPECT_DOUBLE_EQ(dsp::wrap_degrees(540.0), 180.0);
  EXPECT_DOUBLE_EQ(dsp::wrap_degrees(-190.0), 170.0);
  EXPECT_DOUBLE_EQ(dsp::wrap_degrees(359.0), -1.0);
  EXPECT_DOUBLE_EQ(dsp::wrap_degrees(0.0), 0.0);
}

TEST(TriggerPhase, LocalPeakClimbsToTheLobe) {
  const std::vector<cf> values{{1, 0}, {2, 0}, {5, 0}, {3, 0}, {1, 0}, {4, 0}};
  EXPECT_EQ(dsp::local_peak(values, 0), 2U);
  EXPECT_EQ(dsp::local_peak(values, 3), 2U);
  EXPECT_EQ(dsp::local_peak(values, 2), 2U);
  EXPECT_EQ(dsp::local_peak(values, 5), 5U) << "the last point is a peak";
}

// With a wide view (cells of 24 Hz) the main lobe of a tone spans several
// cells; all of them must give the phase of the tone at the trigger, not
// only the peak (refining at each point gave -135 to +170 degrees for a
// tone whose phase is -90).
TEST(TriggerPhase, MainLobeGivesThePhaseOfTheTone) {
  const double fs = 48000.0;
  dsp::frequency_view v;
  v.width = 1000;
  v.high_frequency = fs / 2.0;
  const dsp::frequency_grid grid{v, fs};
  const std::size_t n =
      instruments::spectrum_analyzer_policy::timing_for(grid).window_length;
  dsp::spectrum_estimator estimator{grid, n};
  const double offset = -0.5;  // trigger half a sample before the window
  std::vector<float> x(n);
  for (std::size_t k = 0; k < n; ++k) {
    // sin(w (t - p)) is cos at -90 degrees at the trigger p.
    x[k] = static_cast<float>(
        0.1 *
        std::sin(2.0 * PI * 500.0 * (static_cast<double>(k) - offset) / fs));
  }
  std::vector<cf> fine(estimator.plan().size());
  std::vector<cf> cells(grid.size());
  std::vector<std::size_t> peaks(grid.size());
  std::vector<float> phases(grid.size());
  estimator.compute(x, fine);
  dsp::cell_peaks(fine, estimator.plan().cell_offsets(), cells, peaks);
  dsp::trigger_phases(fine, estimator.plan().frequencies(), peaks,
                      {fs, n, offset}, phases);
  float top = 0.0F;
  for (const cf c : cells) {
    top = std::max(top, std::abs(c));
  }
  std::size_t checked = 0;
  for (std::size_t k = 0; k < cells.size(); ++k) {
    // The main lobe of the Blackman, above its -58 dB side lobes.
    if (std::abs(cells[k]) < top * 0.002F) {  // -54 dB
      continue;
    }
    ++checked;
    EXPECT_LT(angle_error(phases[k], -90.0), 1.0) << grid.points()[k] << " Hz";
  }
  EXPECT_GE(checked, 4U) << "the lobe spans several cells";
}

}  // namespace
