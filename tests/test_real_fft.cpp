/* Pruebas unitarias del motor de FFT real.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar el motor FFT compartido por OLA, OLS y la
 * convolución particionada.
 */

/**
 * @file test_real_fft.cpp
 * @brief Unit tests of dsp::real_fft.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "dsp/real_fft.h"

namespace {

using cplx = std::complex<double>;

/// Tolerance for time-domain samples of magnitude about 1.
constexpr float TIME_TOLERANCE = 1e-5F;
/// Tolerance for bins, which add up to N samples.
constexpr double BIN_TOLERANCE = 1e-3;

/// A deterministic test signal with several frequencies.
std::vector<float> test_signal(std::size_t n) {
  std::vector<float> x(n);
  for (std::size_t i = 0; i < n; ++i) {
    const auto t = static_cast<double>(i);
    x[i] =
        static_cast<float>(0.7 * std::sin(0.31 * t) + 0.2 * std::cos(1.7 * t) +
                           0.05 * static_cast<double>(i % 3));
  }
  return x;
}

/// DFT by its definition, in double precision, of @p x zero padded to
/// @p n samples.  Returns the n/2 + 1 bins that a real FFT computes.
std::vector<cplx> direct_dft(std::span<const float> x, std::size_t n) {
  std::vector<cplx> out(n / 2 + 1);
  for (std::size_t k = 0; k < out.size(); ++k) {
    for (std::size_t i = 0; i < x.size(); ++i) {
      const double angle = -2.0 * std::numbers::pi *
                           static_cast<double>((k * i) % n) /
                           static_cast<double>(n);
      out[k] += static_cast<double>(x[i]) * std::polar(1.0, angle);
    }
  }
  return out;
}

void expect_bins_near(std::span<const std::complex<float>> actual,
                      std::span<const cplx> expected) {
  ASSERT_EQ(actual.size(), expected.size());
  for (std::size_t k = 0; k < actual.size(); ++k) {
    EXPECT_NEAR(actual[k].real(), expected[k].real(), BIN_TOLERANCE)
        << "k = " << k;
    EXPECT_NEAR(actual[k].imag(), expected[k].imag(), BIN_TOLERANCE)
        << "k = " << k;
  }
}

void expect_round_trip(dsp::real_fft& fft) {
  const std::vector<float> x = test_signal(fft.size());
  std::ranges::copy(x, fft.signal().begin());
  fft.forward();
  std::ranges::fill(fft.signal(), 0.0F);  // the inverse must rewrite it
  fft.inverse();
  for (std::size_t i = 0; i < x.size(); ++i) {
    EXPECT_NEAR(fft.signal()[i], x[i], TIME_TOLERANCE) << "i = " << i;
  }
}

TEST(RealFftTest, RejectsInvalidSizes) {
  EXPECT_THROW(dsp::real_fft{0}, std::invalid_argument);
  EXPECT_THROW(dsp::real_fft{1}, std::invalid_argument);
  EXPECT_THROW(dsp::real_fft{63}, std::invalid_argument);
}

TEST(RealFftTest, ReportsSizeAndBins) {
  dsp::real_fft fft(16);
  EXPECT_EQ(fft.size(), 16U);
  EXPECT_EQ(fft.bins(), 9U);
  EXPECT_EQ(fft.signal().size(), 16U);
  EXPECT_EQ(fft.spectrum().size(), 9U);
}

TEST(RealFftTest, StartsZeroedEvenAfterMeasuring) {
  dsp::real_fft fft(32, dsp::fft_planning::measure);
  EXPECT_TRUE(
      std::ranges::all_of(fft.signal(), [](float v) { return v == 0.0F; }));
  EXPECT_TRUE(std::ranges::all_of(fft.spectrum(), [](std::complex<float> v) {
    return v == std::complex<float>{};
  }));
}

TEST(RealFftTest, InverseUndoesForwardIncludingTheOneOverNScale) {
  dsp::real_fft fft(64);
  expect_round_trip(fft);
}

TEST(RealFftTest, ForwardMatchesTheDftDefinition) {
  constexpr std::size_t n = 32;
  dsp::real_fft fft(n);
  const std::vector<float> x = test_signal(n);
  std::ranges::copy(x, fft.signal().begin());
  fft.forward();
  expect_bins_near(fft.spectrum(), direct_dft(x, n));
}

TEST(RealFftTest, ImpulseHasAFlatSpectrum) {
  dsp::real_fft fft(16);
  fft.signal()[0] = 1.0F;
  fft.forward();
  const std::vector<cplx> ones(fft.bins(), cplx{1.0, 0.0});
  expect_bins_near(fft.spectrum(), ones);
}

TEST(RealFftTest, DelayedImpulseHasUnitMagnitudeAndLinearPhase) {
  constexpr std::size_t n = 16;
  constexpr std::size_t delay = 3;
  dsp::real_fft fft(n);
  fft.signal()[delay] = 1.0F;
  fft.forward();
  std::vector<cplx> expected(fft.bins());
  for (std::size_t k = 0; k < expected.size(); ++k) {
    expected[k] = std::polar(1.0, -2.0 * std::numbers::pi *
                                      static_cast<double>(k * delay) /
                                      static_cast<double>(n));
  }
  expect_bins_near(fft.spectrum(), expected);
}

TEST(RealFftTest, SpectrumOfZeroPadsAShortSignal) {
  constexpr std::size_t n = 32;
  dsp::real_fft fft(n);
  std::ranges::fill(fft.signal(), 5.0F);  // stale data must not leak in
  const std::vector<float> h = test_signal(10);
  std::vector<std::complex<float>> spectrum(fft.bins());
  fft.spectrum_of(h, spectrum);
  expect_bins_near(spectrum, direct_dft(h, n));
}

TEST(RealFftTest, SpectrumOfRejectsWrongSizes) {
  dsp::real_fft fft(16);
  const std::vector<float> too_long(17, 1.0F);
  const std::vector<float> short_signal(4, 1.0F);
  std::vector<std::complex<float>> out(fft.bins());
  std::vector<std::complex<float>> wrong_out(fft.bins() + 1);
  EXPECT_THROW(fft.spectrum_of(too_long, out), std::invalid_argument);
  EXPECT_THROW(fft.spectrum_of(short_signal, wrong_out), std::invalid_argument);
}

TEST(RealFftTest, MovedEngineKeepsWorking) {
  dsp::real_fft original(32);
  dsp::real_fft moved(std::move(original));
  EXPECT_EQ(moved.size(), 32U);
  expect_round_trip(moved);

  dsp::real_fft assigned(8);
  assigned = std::move(moved);
  EXPECT_EQ(assigned.size(), 32U);
  expect_round_trip(assigned);
}

}  // namespace