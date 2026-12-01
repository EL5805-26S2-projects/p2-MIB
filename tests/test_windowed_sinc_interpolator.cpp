/* Pruebas del interpolador sinc enventanado: forma del kernel, paso exacto
 * por las muestras, señal constante, fidelidad de senoidales hasta 0,4 Fs
 * (NFR-4) y lectura desde el historial.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que la traza con pocas muestras por pixel sigue a
 * la señal continua con error menor al 1 % de la amplitud (M1-05).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#include "dsp/sample_history.h"
#include "dsp/windowed_sinc_interpolator.h"

namespace {

constexpr double PI = std::numbers::pi;

/// sin(2 pi r n + phase) for n = 0 .. count-1, with r = F / F_s.
std::vector<float> sine(double r, std::size_t count, double phase) {
  std::vector<float> s(count);
  for (std::size_t n = 0; n < count; ++n) {
    s[n] = static_cast<float>(std::sin(2.0 * PI * r * n + phase));
  }
  return s;
}

}  // namespace

// The kernel is 1 at 0, 0 at the other integers, symmetric, and 0 beyond K.
TEST(WindowedSincTest, KernelShape) {
  const dsp::windowed_sinc_interpolator interp;
  const auto k = static_cast<double>(interp.half_width());
  EXPECT_NEAR(interp.kernel(0.0), 1.0, 1e-12);
  for (int n = 1; n < 16; ++n) {
    EXPECT_NEAR(interp.kernel(n), 0.0, 1e-12) << "n = " << n;
    EXPECT_NEAR(interp.kernel(n - 0.3), interp.kernel(-(n - 0.3)), 1e-12);
  }
  EXPECT_DOUBLE_EQ(interp.kernel(k), 0.0);
  EXPECT_DOUBLE_EQ(interp.kernel(-k - 1.0), 0.0);
}

// At integer positions the interpolation returns the samples themselves.
TEST(WindowedSincTest, PassesThroughTheSamples) {
  const dsp::windowed_sinc_interpolator interp;
  const auto s = sine(0.37, 200, 0.4);
  for (std::size_t n = 40; n < 160; ++n) {
    EXPECT_NEAR(interp.interpolate(s, static_cast<double>(n)), s[n], 1e-6);
  }
}

// A constant signal stays exactly constant between samples (gain 1 at DC,
// thanks to the normalized rows).
TEST(WindowedSincTest, KeepsAConstantSignal) {
  const dsp::windowed_sinc_interpolator interp;
  const std::vector<float> s(100, 0.25f);
  for (double t = 30.0; t < 70.0; t += 0.173) {
    EXPECT_NEAR(interp.interpolate(s, t), 0.25f, 1e-6);
  }
}

// NFR-4: for sines up to 0.4 F_s, the value between samples differs from
// the continuous sine by less than 1 % of the amplitude.  The design gives
// about 1e-4, so the test asks for 1e-3 (ten times below the limit).
TEST(WindowedSincTest, FollowsBandLimitedSinesUpToFourTenthsOfFs) {
  const dsp::windowed_sinc_interpolator interp;
  for (double r : {0.001, 0.05, 0.13, 0.25, 0.33, 0.4}) {
    for (double phase : {0.0, 1.1, 2.9}) {
      const auto s = sine(r, 400, phase);
      double worst = 0.0;
      for (double t = 100.0; t < 300.0; t += 0.0371) {
        const double exact = std::sin(2.0 * PI * r * t + phase);
        worst = std::max(worst, std::fabs(interp.interpolate(s, t) - exact));
      }
      EXPECT_LT(worst, 1e-3) << "F/Fs = " << r << ", phase = " << phase;
    }
  }
}

// Linear interpolation between samples, for comparison, misses NFR-4 by
// far at 0.4 F_s: the sinc kernel is what makes the difference.
TEST(WindowedSincTest, LinearInterpolationWouldNotBeEnough) {
  const auto s = sine(0.4, 400, 0.3);
  double worst = 0.0;
  for (double t = 100.0; t < 300.0; t += 0.0371) {
    const auto n = static_cast<std::size_t>(t);
    const double f = t - static_cast<double>(n);
    const double linear = s[n] + f * (s[n + 1] - s[n]);
    worst =
        std::max(worst, std::fabs(linear - std::sin(2.0 * PI * 0.4 * t + 0.3)));
  }
  EXPECT_GT(worst, 0.1);  // more than 10 % of the amplitude
}

// With a history the positions are absolute indices, and points within K
// samples of the ends only read the samples that exist.
TEST(WindowedSincTest, WorksOnASampleHistory) {
  const dsp::windowed_sinc_interpolator interp;
  dsp::sample_history history(1024);
  const auto s = sine(0.2, 3000, 0.0);
  history.push(s);  // available: [1976, 3000)
  const double t = 2500.37;
  EXPECT_NEAR(interp.interpolate(history, t), std::sin(2.0 * PI * 0.2 * t),
              1e-3);
  // At the edges nothing is read outside the history (ASan would catch it).
  const float edge = interp.interpolate(history, 2999.5);
  EXPECT_TRUE(std::isfinite(edge));
  EXPECT_FLOAT_EQ(interp.interpolate(history, 100.0), 0.0f);
}

// A non-finite position gives 0 instead of undefined behaviour.
TEST(WindowedSincTest, NonFinitePositionGivesZero) {
  const dsp::windowed_sinc_interpolator interp;
  const std::vector<float> s(64, 1.0f);
  EXPECT_FLOAT_EQ(interp.interpolate(s, std::nan("")), 0.0f);
}
