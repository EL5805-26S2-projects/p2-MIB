/* Pruebas de la ventana de análisis Blackman: coeficientes, simetría,
 * calibración de amplitud, lóbulos laterales y factor de resolución.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-03 (#24). Verificar FR-13 (una senoidal de amplitud A se
 * muestra como A) y los lóbulos que necesita NFR-12, con DTFT directa para
 * no depender del estimador (#25).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "dsp/analysis_window.h"

namespace {

using dsp::analysis_window;

constexpr double PI = std::numbers::pi;

/// |sum x[n] e^{-j 2 pi f n}|, with f in cycles per sample.
double dtft_magnitude(const std::vector<float>& x, double f) {
  std::complex<double> acc{0.0, 0.0};
  for (std::size_t n = 0; n < x.size(); ++n) {
    acc += static_cast<double>(x[n]) *
           std::polar(1.0, -2.0 * PI * f * static_cast<double>(n));
  }
  return std::abs(acc);
}

/// Normalized |W(f)| / W(0) in dB, f in bins (1/N cycles per sample).
double window_db(const analysis_window& w, double bins) {
  const std::vector<float> c(w.coefficients().begin(), w.coefficients().end());
  const double f = bins / static_cast<double>(w.size());
  return 20.0 * std::log10(dtft_magnitude(c, f) / w.coherent_sum());
}

// ------------------------------------------------------------ coefficients

TEST(AnalysisWindow, RejectsFewerThanThreeSamples) {
  EXPECT_THROW(analysis_window{0}, std::invalid_argument);
  EXPECT_THROW(analysis_window{1}, std::invalid_argument);
  EXPECT_THROW(analysis_window{2}, std::invalid_argument);
  EXPECT_NO_THROW(analysis_window{3});
}

TEST(AnalysisWindow, ThreeSamplesAreZeroOneZero) {
  const analysis_window w(3);
  EXPECT_NEAR(w.coefficients()[0], 0.0f, 1e-7f);
  EXPECT_NEAR(w.coefficients()[1], 1.0f, 1e-7f);
  EXPECT_NEAR(w.coefficients()[2], 0.0f, 1e-7f);
}

TEST(AnalysisWindow, CoefficientsFollowTheClassicBlackmanFormula) {
  for (std::size_t n_len : {3u, 64u, 1000u, 4801u}) {
    const analysis_window w(n_len);
    ASSERT_EQ(w.size(), n_len);
    const double den = static_cast<double>(n_len - 1);
    for (std::size_t n = 0; n < n_len; ++n) {
      const double x = 2.0 * PI * static_cast<double>(n) / den;
      const double expected = 0.42 - 0.5 * std::cos(x) + 0.08 * std::cos(2 * x);
      EXPECT_NEAR(w.coefficients()[n], expected, 1e-6)
          << "N=" << n_len << " n=" << n;
    }
  }
}

TEST(AnalysisWindow, IsSymmetricWithZeroEndsAndUnitCentre) {
  const analysis_window w(1001);
  const auto c = w.coefficients();
  for (std::size_t n = 0; n < c.size(); ++n) {
    EXPECT_FLOAT_EQ(c[n], c[c.size() - 1 - n]) << "n=" << n;
  }
  EXPECT_NEAR(c.front(), 0.0f, 1e-7f);
  EXPECT_NEAR(c.back(), 0.0f, 1e-7f);
  EXPECT_NEAR(c[500], 1.0f, 1e-6f);
}

TEST(AnalysisWindow, CoherentSumIsPointFortyTwoTimesNMinusOne) {
  // The cosine terms sum to 1 over n = 0 ... N-1 of the symmetric form.
  for (std::size_t n_len : {64u, 1000u, 84000u}) {
    const analysis_window w(n_len);
    const double expected = 0.42 * static_cast<double>(n_len - 1);
    EXPECT_NEAR(w.coherent_sum(), expected, expected * 1e-6) << n_len;
    EXPECT_DOUBLE_EQ(w.amplitude_scale(), 2.0 / w.coherent_sum());
  }
}

TEST(AnalysisWindow, ApplyMultipliesSampleBySample) {
  const analysis_window w(257);
  std::vector<float> in(257);
  std::vector<float> out(257, -1.0f);
  for (std::size_t n = 0; n < in.size(); ++n) {
    in[n] = 0.5f + 0.001f * static_cast<float>(n);
  }
  w.apply(in, out);
  for (std::size_t n = 0; n < in.size(); ++n) {
    EXPECT_FLOAT_EQ(out[n], in[n] * w.coefficients()[n]) << n;
  }
}

// ------------------------------------------------------------- calibration

/// A sinusoid of amplitude A, windowed and scaled, peaks at A.  The peak is
/// searched on a fine grid around the tone, as the estimator's maximum per
/// cell does, so scalloping does not enter here.  Frequencies are in cycles
/// per sample, so the result does not depend on F_s.  Tones near 0 Hz,
/// where the image at -f matters, are the job of the analyzer's minimum
/// window duration (#25), not of the window.
TEST(AnalysisWindow, CalibratedPeakEqualsTheAmplitude) {
  const std::size_t n_len = 4096;
  const analysis_window w(n_len);
  for (double f_rel : {0.05, 0.2, 0.45}) {  // fraction of F_s
    for (double offset_bins : {0.0, 0.25, 0.5}) {
      for (double amplitude : {0.01, 0.3, 1.0}) {
        const double f0 = f_rel + offset_bins / static_cast<double>(n_len);
        std::vector<float> x(n_len);
        for (std::size_t n = 0; n < n_len; ++n) {
          x[n] = static_cast<float>(
              amplitude *
              std::cos(2.0 * PI * f0 * static_cast<double>(n) + 0.7));
        }
        std::vector<float> xw(n_len);
        w.apply(x, xw);
        double peak = 0.0;
        for (int k = -100; k <= 100; ++k) {  // +-1 bin, 0.01 bin steps
          const double f = f0 + 0.01 * k / static_cast<double>(n_len);
          peak = std::max(peak, dtft_magnitude(xw, f));
        }
        const double err_db =
            20.0 * std::log10(peak * w.amplitude_scale() / amplitude);
        EXPECT_NEAR(err_db, 0.0, 0.1)
            << "f=" << f_rel << " Fs, offset=" << offset_bins
            << " A=" << amplitude;
      }
    }
  }
}

// --------------------------------------------------------------- sidelobes

TEST(AnalysisWindow, PeakSidelobeIsAboutMinus58dB) {
  const analysis_window w(512);
  double highest = -1e9;
  for (double b = 3.0; b <= 20.0; b += 0.01) {  // main lobe ends at 3 bins
    highest = std::max(highest, window_db(w, b));
  }
  EXPECT_LT(highest, -57.5);
  EXPECT_GT(highest, -60.0);  // it is a Blackman, not something else
}

/// NFR-12: a tone 60 dB weaker at 10 dFr or more is measured within +-1 dB
/// only if the leakage of the strong one stays about 19 dB below it, that
/// is, below -79 dB.  With T = c / dFr, 10 dFr is 10 c bins.
TEST(AnalysisWindow, LeakageBeyondTenResolutionsIsBelowNfr12Need) {
  const analysis_window w(512);
  const double start = 10.0 * analysis_window::RESOLUTION_FACTOR;
  double highest = -1e9;
  for (double b = start; b <= start + 40.0; b += 0.02) {
    highest = std::max(highest, window_db(w, b));
  }
  EXPECT_LT(highest, -79.0);
}

// -------------------------------------------------------------- resolution

TEST(AnalysisWindow, ResolutionAndDurationAreInverse) {
  EXPECT_DOUBLE_EQ(analysis_window::resolution_of(1.75), 2.0);
  EXPECT_DOUBLE_EQ(analysis_window::duration_for(2.0), 1.75);
  for (double t : {0.005, 0.04, 0.0625, 0.5}) {
    EXPECT_NEAR(
        analysis_window::duration_for(analysis_window::resolution_of(t)), t,
        t * 1e-12);
  }
  // NFR-18 asks the shown resolution of the spectrogram to be at most 4/Tw.
  EXPECT_LE(analysis_window::RESOLUTION_FACTOR, 4.0);
}

}  // namespace
