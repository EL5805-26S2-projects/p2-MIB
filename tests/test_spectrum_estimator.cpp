/* Pruebas del estimador espectral: igualdad con la DTFT calibrada en toda la
 * rejilla fina (bins y tramos de chirp-z) y amplitud de un tono en su celda
 * en vistas anchas, angostas y logarítmicas.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25. Verificar que la primera etapa entrega la DTFT calibrada
 * de la ventana con la misma referencia de fase en todos los puntos, y que
 * junto con cell_peaks muestra la amplitud de FR-13 dentro de NFR-10.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "dsp/analysis_window.h"
#include "dsp/cell_peaks.h"
#include "dsp/frequency_grid.h"
#include "dsp/spectrum_estimator.h"

namespace {

using cd = std::complex<double>;
using cf = std::complex<float>;
using dsp::frequency_grid;
using dsp::spectrum_estimator;
using instruments::frequency_axis;

constexpr double PI = std::numbers::pi;

/// A cos(2 pi f n / fs + phase), n = 0 ... n_samples - 1.
std::vector<float> tone(double amplitude, double f, double fs,
                        std::size_t n_samples, double phase = 0.3) {
  std::vector<float> x(n_samples);
  for (std::size_t n = 0; n < n_samples; ++n) {
    x[n] = static_cast<float>(
        amplitude *
        std::cos(2.0 * PI * f * static_cast<double>(n) / fs + phase));
  }
  return x;
}

/// Magnitude, in dB relative to @p amplitude, of the cell that holds @p f.
double cell_level_db(spectrum_estimator& estimator, const frequency_grid& grid,
                     const std::vector<float>& x, double f, double amplitude) {
  std::vector<cf> fine(estimator.plan().size());
  estimator.compute(x, fine);
  std::vector<cf> cells(grid.size());
  dsp::cell_peaks(fine, estimator.plan().cell_offsets(), cells);
  const auto edges = grid.edges();
  std::size_t k = 0;
  while (k + 1 < grid.size() && edges[k + 1] <= f) {
    ++k;
  }
  return 20.0 * std::log10(std::abs(cells[k]) / amplitude);
}

TEST(SpectrumEstimator, RejectsAWindowTooShort) {
  const frequency_grid grid{{}, 48000.0};
  EXPECT_THROW(spectrum_estimator(grid, 2), std::invalid_argument);
}

TEST(SpectrumEstimator, MatchesTheCalibratedDtftOnTheWholeFineGrid) {
  // Log view: bins above ~770 Hz, one chirp-z segment below.
  const double fs = 48000.0;
  const std::size_t n = 4000;
  const frequency_grid grid{{2000, 10.0, 24000.0, frequency_axis::logarithmic},
                            fs};
  spectrum_estimator estimator{grid, n};
  const auto& plan = estimator.plan();
  ASSERT_TRUE(plan.uses_fft());
  ASSERT_FALSE(plan.segments().empty());

  std::mt19937 rng{25};
  std::uniform_real_distribution<float> noise{-1.0F, 1.0F};
  std::vector<float> x(n);
  for (float& v : x) {
    v = noise(rng);
  }
  std::vector<cf> out(plan.size());
  estimator.compute(x, out);

  const dsp::analysis_window window{n};
  std::vector<double> xw(n);
  double total = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    xw[i] = static_cast<double>(x[i]) *
            static_cast<double>(window.coefficients()[i]);
    total += std::abs(xw[i]);
  }
  const double scale = window.amplitude_scale();
  const double tolerance = 1e-5 * scale * total;
  const auto f = plan.frequencies();
  for (std::size_t i = 0; i < f.size(); i += (i + 37 < f.size() ? 37 : 1)) {
    cd expected{0.0, 0.0};
    for (std::size_t m = 0; m < n; ++m) {
      expected += xw[m] * std::polar(1.0, -2.0 * PI * f[i] *
                                              static_cast<double>(m) / fs);
    }
    expected *= scale;
    ASSERT_NEAR(out[i].real(), expected.real(), tolerance) << f[i] << " Hz";
    ASSERT_NEAR(out[i].imag(), expected.imag(), tolerance) << f[i] << " Hz";
  }
}

TEST(SpectrumEstimator, ToneShowsItsAmplitudeInALinearView) {
  // Cells of 20 Hz, only bins.
  const double fs = 48000.0;
  const frequency_grid grid{{1001, 0.0, 20000.0, frequency_axis::linear}, fs};
  spectrum_estimator estimator{grid, 4800};
  for (const double f : {1234.5, 7777.7, 19990.0}) {
    const auto x = tone(0.5, f, fs, 4800);
    EXPECT_NEAR(cell_level_db(estimator, grid, x, f, 0.5), 0.0, 0.5)
        << f << " Hz";
  }
}

TEST(SpectrumEstimator, ToneShowsItsAmplitudeInAViewNarrowerThanABin) {
  // Cells of 0.02 Hz, only chirp-z.
  const double fs = 48000.0;
  const std::size_t n = 84000;
  const frequency_grid grid{{1001, 990.0, 1010.0, frequency_axis::linear}, fs};
  spectrum_estimator estimator{grid, n};
  ASSERT_FALSE(estimator.plan().uses_fft());
  const double f = 1000.013;
  const auto x = tone(0.25, f, fs, n);
  EXPECT_NEAR(cell_level_db(estimator, grid, x, f, 0.25), 0.0, 0.5);
}

TEST(SpectrumEstimator, ToneShowsItsAmplitudeOnBothSidesOfALogView) {
  // 20.3 Hz falls in a narrow cell (chirp-z), 5000.7 Hz in a wide one.
  const double fs = 48000.0;
  const std::size_t n = 84000;
  const frequency_grid grid{{2000, 10.0, 24000.0, frequency_axis::logarithmic},
                            fs};
  spectrum_estimator estimator{grid, n};
  ASSERT_TRUE(estimator.plan().uses_fft());
  ASSERT_FALSE(estimator.plan().segments().empty());
  for (const double f : {20.3, 5000.7}) {
    const auto x = tone(0.5, f, fs, n);
    EXPECT_NEAR(cell_level_db(estimator, grid, x, f, 0.5), 0.0, 0.5)
        << f << " Hz";
  }
}

TEST(SpectrumEstimator, IsReusableAndMovable) {
  const double fs = 48000.0;
  const std::size_t n = 4000;
  const frequency_grid grid{{500, 10.0, 24000.0, frequency_axis::logarithmic},
                            fs};
  spectrum_estimator estimator{grid, n};
  const auto x = tone(0.7, 440.0, fs, n);
  std::vector<cf> first(estimator.plan().size());
  std::vector<cf> second(first.size());
  estimator.compute(x, first);
  estimator.compute(x, second);
  EXPECT_EQ(first, second);

  spectrum_estimator moved{std::move(estimator)};
  std::vector<cf> third(first.size());
  moved.compute(x, third);
  EXPECT_EQ(first, third);
}

}  // namespace
