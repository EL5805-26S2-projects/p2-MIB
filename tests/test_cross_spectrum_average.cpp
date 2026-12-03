/* Pruebas del promedio de espectros cruzados: ganancia y fase de H,
 * arranque rápido, olvido exponencial, reinicio y entrada sin energía.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03): plan de pruebas acordado antes de implementar.
 */

#include <gtest/gtest.h>

#include <complex>
#include <cstddef>
#include <vector>

#include "dsp/cross_spectrum_average.h"

namespace {

using cf = std::complex<float>;

std::vector<cf> scaled(const std::vector<cf>& x, cf factor) {
  std::vector<cf> y(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) {
    y[i] = factor * x[i];
  }
  return y;
}

const std::vector<cf> INPUT{{1.0F, 0.0F}, {0.0F, 2.0F}, {-0.5F, 0.5F}};

std::vector<cf> response_of(const dsp::cross_spectrum_average& average) {
  std::vector<cf> h(average.size());
  average.response(h);
  return h;
}

TEST(CrossSpectrumAverage, GainAndPhaseOfTheSystem) {
  dsp::cross_spectrum_average average;
  average.resize(INPUT.size(), 10.0);
  const cf system = std::polar(2.0F, 0.7F);
  average.add(INPUT, scaled(INPUT, system));
  for (const cf h : response_of(average)) {
    EXPECT_NEAR(std::abs(h), 2.0F, 1e-6F);
    EXPECT_NEAR(std::arg(h), 0.7F, 1e-6F);
  }
}

TEST(CrossSpectrumAverage, FirstWindowsFormAPlainMean) {
  dsp::cross_spectrum_average average;
  average.resize(INPUT.size(), 100.0);
  // With equal input power, the mean of S_xy / S_xx is the mean gain.
  average.add(INPUT, scaled(INPUT, 1.0F));
  average.add(INPUT, scaled(INPUT, 3.0F));
  EXPECT_EQ(average.count(), 2U);
  for (const cf h : response_of(average)) {
    EXPECT_NEAR(std::abs(h), 2.0F, 1e-6F);
  }
}

TEST(CrossSpectrumAverage, ForgetsAnOldSystem) {
  dsp::cross_spectrum_average average;
  const double memory = 4.0;
  average.resize(INPUT.size(), memory);
  for (int k = 0; k < 10; ++k) {
    average.add(INPUT, scaled(INPUT, 1.0F));
  }
  for (int k = 0; k < 60; ++k) {
    average.add(INPUT, scaled(INPUT, 2.0F));
  }
  // The old system weighs (1 - 1 / memory)^60, about 3e-8.
  for (const cf h : response_of(average)) {
    EXPECT_NEAR(std::abs(h), 2.0F, 1e-5F);
  }
}

TEST(CrossSpectrumAverage, ResetForgetsEverything) {
  dsp::cross_spectrum_average average;
  average.resize(INPUT.size(), 10.0);
  average.add(INPUT, scaled(INPUT, 5.0F));
  average.reset();
  EXPECT_EQ(average.count(), 0U);
  average.add(INPUT, scaled(INPUT, 2.0F));
  for (const cf h : response_of(average)) {
    EXPECT_NEAR(std::abs(h), 2.0F, 1e-6F);
  }
}

TEST(CrossSpectrumAverage, NoInputEnergyGivesZero) {
  dsp::cross_spectrum_average average;
  average.resize(3, 10.0);
  const std::vector<cf> x{{1.0F, 0.0F}, {0.0F, 0.0F}, {1e-7F, 0.0F}};
  average.add(x, scaled(x, 2.0F));
  const auto h = response_of(average);
  EXPECT_NEAR(std::abs(h[0]), 2.0F, 1e-6F);
  EXPECT_EQ(h[1], cf{}) << "no energy at all";
  EXPECT_EQ(h[2], cf{}) << "140 dB below the strongest point";
}

TEST(CrossSpectrumAverage, EmptyAverageGivesZero) {
  dsp::cross_spectrum_average average;
  average.resize(INPUT.size(), 10.0);
  for (const cf h : response_of(average)) {
    EXPECT_EQ(h, cf{});
  }
}

}  // namespace
