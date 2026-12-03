/* Pruebas del diseño de las bandas del ecualizador y de su respuesta
 * teórica: ganancia plana, una banda a +20 dB, coincidencia con el
 * ecualizador real, bandas sobre 0,45 Fs y comparación con H medida por el
 * analizador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #35 (M3-05): plan de pruebas acordado antes de implementar.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <random>
#include <span>
#include <vector>

#include "dsp/equalizer.h"
#include "dsp/equalizer_design.h"
#include "dsp/trigger_phase.h"
#include "instruments/spectrum_analyzer.h"
#include "spectrum_test_support.h"

namespace {

using cd = std::complex<double>;
using gains = std::array<float, dsp::EQ_NUM_BANDS>;
namespace design = dsp::equalizer_design;

constexpr double PI = std::numbers::pi;
constexpr std::size_t BLOCK = 256;

/// Alternating boosts and cuts, as for the third graph of the report.
constexpr gains NON_FLAT{6.0F,  -6.0F, 12.0F,  -12.0F, 6.0F,
                         -6.0F, 12.0F, -12.0F, 6.0F,   -6.0F};

std::vector<double> log_frequencies(double low, double high,
                                    std::size_t count) {
  std::vector<double> f(count);
  for (std::size_t i = 0; i < count; ++i) {
    f[i] = low * std::pow(high / low, static_cast<double>(i) /
                                          static_cast<double>(count - 1));
  }
  return f;
}

std::vector<cd> theory(const gains& g, double fs, std::span<const double> f) {
  std::vector<cd> h(f.size());
  design::response(g, fs, f, h);
  return h;
}

/// An equalizer prepared at @p fs, enabled, with the gains @p g; the
/// cross-fade is run on silence so the stage is fully engaged.
void engage(dsp::equalizer<float>& eq, std::size_t fs, const gains& g) {
  eq.prepare(fs, BLOCK);
  for (std::size_t band = 0; band < dsp::EQ_NUM_BANDS; ++band) {
    eq.set_band_gain_db(band, g[band]);
  }
  eq.set_enabled(true);
  std::vector<float> silence(fs / 10, 0.0F);
  for (std::size_t i = 0; i < silence.size(); i += BLOCK) {
    const auto block = std::span<float>(silence).subspan(
        i, std::min(BLOCK, silence.size() - i));
    eq.process(block, block);
  }
}

/// @p x through @p eq, in blocks of BLOCK samples.
std::vector<float> filtered(dsp::equalizer<float>& eq,
                            const std::vector<float>& x) {
  std::vector<float> y(x.size());
  for (std::size_t i = 0; i < x.size(); i += BLOCK) {
    const std::size_t count = std::min(BLOCK, x.size() - i);
    eq.process(std::span<const float>(x).subspan(i, count),
               std::span<float>(y).subspan(i, count));
  }
  return y;
}

TEST(EqualizerDesign, FlatGainsGiveUnity) {
  const auto f = log_frequencies(10.0, 23000.0, 200);
  for (const cd h : theory(gains{}, 48000.0, f)) {
    EXPECT_NEAR(std::abs(h - 1.0), 0.0, 1e-12);
  }
}

TEST(EqualizerDesign, OneBandAtPlusTwentyDecibels) {
  gains g{};
  g[5] = 20.0F;  // 1 kHz
  const std::vector<double> f{1000.0};
  const cd h = theory(g, 48000.0, f)[0];
  EXPECT_NEAR(20.0 * std::log10(std::abs(h)), 20.0, 1e-5);
  EXPECT_NEAR(std::arg(h), 0.0, 1e-6) << "the extractor peaks in phase";
}

TEST(EqualizerDesign, BandsAboveTheLimitDoNothing) {
  const double fs = 32000.0;  // 16 kHz > 0.45 * 32 kHz
  EXPECT_FALSE(design::band_fits(9, fs));
  EXPECT_TRUE(design::band_fits(8, fs));
  gains g{};
  g[9] = 20.0F;
  const auto f = log_frequencies(10.0, 15900.0, 100);
  for (const cd h : theory(g, fs, f)) {
    EXPECT_EQ(h, cd(1.0, 0.0));
  }
}

// The impulse response of the real stage, transformed at many frequencies,
// equals the theoretical response: both come from equalizer_design.  At
// low frequencies the stage departs from it a little: it computes in float,
// and the 31.5 and 63 Hz bands (Q = 4.5) have their poles so close to the
// unit circle that the rounding moves the response, more at higher F_s.
// Measured worst cases at 96 kHz: 0.18 dB and 1.4 degrees below 100 Hz,
// 0.014 dB and 0.12 degrees from 100 to 500 Hz, 0.001 dB above (rounding
// only the coefficients to float explains little of it).  Hence two
// tolerances, both well below that of NFR-14.
TEST(EqualizerDesign, MatchesTheEqualizer) {
  for (const std::size_t fs : {44100U, 48000U, 96000U}) {
    SCOPED_TRACE(testing::Message() << "F_s = " << fs);
    dsp::equalizer<float> eq;
    engage(eq, fs, NON_FLAT);
    // 2 s: the 31.5 Hz band (Q = 4.5) decays by e^-40 by then.
    std::vector<float> impulse(2 * fs, 0.0F);
    impulse[0] = 1.0F;
    const auto h = filtered(eq, impulse);
    const auto f = log_frequencies(20.0, 0.45 * static_cast<double>(fs), 50);
    const auto expected = theory(NON_FLAT, static_cast<double>(fs), f);
    for (std::size_t i = 0; i < f.size(); ++i) {
      const bool low = f[i] < 100.0;
      const double max_db = low ? 0.25 : 0.05;
      const double max_degrees = low ? 2.0 : 0.5;
      const double w = 2.0 * PI * f[i] / static_cast<double>(fs);
      cd measured = 0.0;
      for (std::size_t n = 0; n < h.size(); ++n) {
        measured += static_cast<double>(h[n]) *
                    std::polar(1.0, -w * static_cast<double>(n));
      }
      EXPECT_NEAR(20.0 * std::log10(std::abs(measured) / std::abs(expected[i])),
                  0.0, max_db)
          << f[i] << " Hz";
      EXPECT_NEAR(
          dsp::wrap_degrees((std::arg(measured) - std::arg(expected[i])) *
                            180.0 / PI),
          0.0, max_degrees)
          << f[i] << " Hz";
    }
  }
}

// What the third graph of the report shows: H measured by the analyzer with
// white noise through the real equalizer, against the theoretical response,
// within the tolerance of NFR-14.  From 100 Hz: the 31.5 Hz band rings for
// about 45 ms, longer than the 10 ms NFR-14 assumes.
TEST(EqualizerDesign, MeasuredResponseFollowsTheTheory) {
  const std::size_t fs = 48000;
  dsp::equalizer<float> eq;
  engage(eq, fs, NON_FLAT);
  std::mt19937 rng(21);
  std::normal_distribution<float> noise(0.0F, 0.05F);
  std::vector<float> x(5 * fs);
  for (float& v : x) {
    v = noise(rng);
  }
  const auto y = filtered(eq, x);

  auto analyzer = spectrum_test::make(
      static_cast<double>(fs),
      spectrum_test::view(1000, 0.0, static_cast<double>(fs) / 2.0,
                          instruments::frequency_axis::linear,
                          instruments::spectrum_quantity::response));
  analyzer->push(x, y);
  instruments::spectrum_frame frame;
  ASSERT_TRUE(analyzer->render(frame));
  std::vector<double> f;
  for (const auto& p : frame.points) {
    f.push_back(p.frequency);
  }
  const auto expected = theory(NON_FLAT, static_cast<double>(fs), f);
  double worst_db = 0.0;
  double worst_degrees = 0.0;
  for (std::size_t k = 0; k < f.size(); ++k) {
    if (f[k] < 100.0 || f[k] > 0.45 * static_cast<double>(fs)) {
      continue;
    }
    worst_db = std::max(worst_db,
                        std::abs(spectrum_test::db(frame.points[k].magnitude) -
                                 spectrum_test::db(std::abs(expected[k]))));
    worst_degrees = std::max(
        worst_degrees,
        std::abs(dsp::wrap_degrees(static_cast<double>(frame.points[k].phase) -
                                   (std::arg(expected[k]) * 180.0 / PI))));
  }
  std::printf(
      "[ RESUMEN  ] H del ecualizador: peor |error| %.3f dB, %.2f grados\n",
      worst_db, worst_degrees);
  EXPECT_LE(worst_db, 0.5);
  EXPECT_LE(worst_degrees, 5.0);
}

}  // namespace
