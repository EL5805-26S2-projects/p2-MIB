/* Pruebas de la transformada chirp-z: igualdad con la DTFT directa en
 * tramos anchos, angostos y del tamaño del analizador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25. Verificar que la chirp-z de Bluestein da la DTFT en
 * cualquier tramo, que es lo que el método híbrido necesita en las celdas
 * más angostas que un bin.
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

#include "dsp/chirp_z.h"
#include "dsp/fft_size.h"

namespace {

using dsp::chirp_z;
using cd = std::complex<double>;

constexpr double PI = std::numbers::pi;

/// sum x[n] exp(-j 2 pi f n), in double.
cd dtft(const std::vector<float>& x, double f) {
  cd acc{0.0, 0.0};
  for (std::size_t n = 0; n < x.size(); ++n) {
    acc += static_cast<double>(x[n]) *
           std::polar(1.0, -2.0 * PI * f * static_cast<double>(n));
  }
  return acc;
}

std::vector<float> random_block(std::size_t n, unsigned seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  std::vector<float> x(n);
  for (auto& v : x) v = u(rng);
  return x;
}

double l1_norm(const std::vector<float>& x) {
  double s = 0.0;
  for (float v : x) s += std::abs(static_cast<double>(v));
  return s;
}

/// Largest |X[k] - DTFT(f0 + k df)| over the checked k, relative to
/// sum |x|, the largest possible |X|.
double relative_error(const std::vector<float>& x, double f0, double df,
                      std::size_t m, std::size_t check_every = 1) {
  chirp_z cz(x.size(), m, f0, df);
  std::vector<chirp_z::complex_type> out(m);
  cz.compute(x, out);
  double worst = 0.0;
  for (std::size_t k = 0; k < m; k += check_every) {
    const cd ref = dtft(x, f0 + df * static_cast<double>(k));
    const cd got{out[k].real(), out[k].imag()};
    worst = std::max(worst, std::abs(got - ref));
  }
  return worst / l1_norm(x);
}

TEST(ChirpZ, RejectsEmptyInputOrOutput) {
  EXPECT_THROW(chirp_z(0, 10, 0.0, 0.01), std::invalid_argument);
  EXPECT_THROW(chirp_z(10, 0, 0.0, 0.01), std::invalid_argument);
}

TEST(ChirpZ, FftLengthFollowsTheSizeRule) {
  const chirp_z cz(1000, 300, 0.1, 1e-4);
  EXPECT_EQ(cz.input_length(), 1000u);
  EXPECT_EQ(cz.points(), 300u);
  EXPECT_EQ(cz.fft_length(), dsp::fft_size(1000 + 300 - 1));
}

TEST(ChirpZ, OneSampleAndOnePoint) {
  EXPECT_LT(relative_error({0.75f}, 0.3, 0.01, 1), 1e-6);
}

/// Grids of every shape the hybrid method uses: the whole band, a part of
/// it, and narrow grids much finer than an FFT bin of the block.
TEST(ChirpZ, MatchesTheDirectDtftOnAnyUniformGrid) {
  struct grid {
    std::size_t n, m;
    double f0, df;
  };
  const grid grids[] = {
      {7, 3, 0.05, 0.1},               // tiny
      {64, 128, 0.0, 1.0 / 256.0},     // whole band, 2x oversampled
      {1000, 300, 0.21, 1e-5},         // narrow: 300 points inside 0.003 cycles
      {3000, 2000, 0.0, 0.25 / 2000},  // half the band
      {4096, 50, 0.4, 1e-4},           // near Nyquist
      {500, 700, 0.1, 1e-3},           // more points than samples
  };
  unsigned seed = 1;
  for (const auto& g : grids) {
    const auto x = random_block(g.n, seed++);
    EXPECT_LT(relative_error(x, g.f0, g.df, g.m), 2e-6)
        << "N=" << g.n << " M=" << g.m << " f0=" << g.f0 << " df=" << g.df;
  }
}

/// The 20 Hz view of the report at 48 kHz: N = 84000 (1.75 s), 1001 points
/// between 990 and 1010 Hz.  Checked on every 50th point to keep the direct
/// DTFT fast.
TEST(ChirpZ, MatchesTheDirectDtftAtTheSizeOfTheAnalyzer) {
  const double fs = 48000.0;
  const auto x = random_block(84000, 99);
  const double df = (20.0 / 1000.0) / fs;
  EXPECT_LT(relative_error(x, 990.0 / fs, df, 1001, 50), 2e-6);
}

TEST(ChirpZ, ToneShowsItsAmplitudeAtItsFrequency) {
  // A cosine of amplitude A on a grid point gives |X| = A N / 2.
  const std::size_t n_len = 2000;
  const double f_tone = 0.123;
  const double amplitude = 0.5;
  std::vector<float> x(n_len);
  for (std::size_t n = 0; n < n_len; ++n) {
    x[n] = static_cast<float>(
        amplitude * std::cos(2.0 * PI * f_tone * static_cast<double>(n)));
  }
  // 21 points around the tone, the tone at k = 10.
  const double df = 1e-5;
  chirp_z cz(n_len, 21, f_tone - 10 * df, df);
  std::vector<chirp_z::complex_type> out(21);
  cz.compute(x, out);
  const double expected = amplitude * static_cast<double>(n_len) / 2.0;
  EXPECT_NEAR(std::abs(out[10]), expected, expected * 1e-3);
  for (std::size_t k = 0; k < out.size(); ++k) {
    EXPECT_LE(std::abs(out[k]), std::abs(out[10]) * (1.0 + 1e-6)) << k;
  }
}

TEST(ChirpZ, IsReusableAndMovable) {
  const auto x1 = random_block(300, 5);
  const auto x2 = random_block(300, 6);
  chirp_z a(300, 40, 0.2, 2e-4);
  std::vector<chirp_z::complex_type> first(40), again(40), moved(40);
  a.compute(x1, first);
  a.compute(x2, again);  // a second block must not leave state behind
  a.compute(x1, again);
  chirp_z b = std::move(a);
  b.compute(x1, moved);
  for (std::size_t k = 0; k < 40; ++k) {
    EXPECT_EQ(first[k], again[k]) << k;
    EXPECT_EQ(first[k], moved[k]) << k;
  }
}

}  // namespace
