/* Pruebas de la posición de las frecuencias en la pantalla del analizador,
 * en eje lineal y logarítmico.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), decisión 5: probar sin Qt el mapeo de la
 * pantalla.
 *
 * Modificación: ampliar, reducir y desplazar, sin salir nunca de los
 * límites de FR-12.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28 (M2-07), decisiones 3 y 5: el criterio de aceptación
 * pide que la vista nunca salga de los límites permitidos.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <random>

#include "app/frequency_navigation.h"
#include "dsp/frequency_grid.h"

namespace {

using app::frequency_at;
using app::frequency_fraction;
using app::pan;
using app::zoom;
using dsp::frequency_view;
using instruments::frequency_axis;

constexpr double FS = 48000.0;

/// Checks the limits of FR-12 on @p v.
void expect_valid(const frequency_view& v, double fs) {
  const double lowest = dsp::lowest_frequency(v.axis);
  EXPECT_GE(v.low_frequency, lowest);
  EXPECT_LE(v.high_frequency, fs / 2.0);
  EXPECT_GE(v.high_frequency - v.low_frequency,
            dsp::MIN_VIEW_SPAN_HZ * (1.0 - 1e-12));
}

TEST(FrequencyNavigation, FractionIsUniformOnTheScaleOfTheAxis) {
  const frequency_view lin{1000, 1000.0, 3000.0, frequency_axis::linear};
  EXPECT_DOUBLE_EQ(frequency_fraction(1000.0, lin), 0.0);
  EXPECT_DOUBLE_EQ(frequency_fraction(2000.0, lin), 0.5);
  EXPECT_DOUBLE_EQ(frequency_fraction(3000.0, lin), 1.0);
  const frequency_view log{1000, 10.0, 10000.0, frequency_axis::logarithmic};
  EXPECT_NEAR(frequency_fraction(100.0, log), 1.0 / 3.0, 1e-12);
  EXPECT_NEAR(frequency_at(2.0 / 3.0, log), 1000.0, 1e-9);
}

TEST(FrequencyNavigation, ZoomInHalvesTheSpanAroundTheCentre) {
  const frequency_view lin{1000, 1000.0, 3000.0, frequency_axis::linear};
  const auto in = zoom(lin, 1.0 / app::ZOOM_FACTOR, FS);
  EXPECT_DOUBLE_EQ(in.low_frequency, 1500.0);
  EXPECT_DOUBLE_EQ(in.high_frequency, 2500.0);
  const frequency_view log{1000, 10.0, 10000.0, frequency_axis::logarithmic};
  const auto log_in = zoom(log, 1.0 / app::ZOOM_FACTOR, FS);
  // Centre 316 Hz on the log scale; half the decades on each side.
  EXPECT_NEAR(log_in.low_frequency, std::pow(10.0, 1.75), 1e-9);
  EXPECT_NEAR(log_in.high_frequency, std::pow(10.0, 3.25), 1e-9);
}

TEST(FrequencyNavigation, ZoomStopsAtTheLimits) {
  frequency_view v{1000, 0.0, 24000.0, frequency_axis::linear};
  v = zoom(v, app::ZOOM_FACTOR, FS);  // already the whole band
  EXPECT_DOUBLE_EQ(v.low_frequency, 0.0);
  EXPECT_DOUBLE_EQ(v.high_frequency, 24000.0);
  for (int i = 0; i < 20; ++i) {
    v = zoom(v, 1.0 / app::ZOOM_FACTOR, FS);
    expect_valid(v, FS);
  }
  EXPECT_NEAR(v.high_frequency - v.low_frequency, dsp::MIN_VIEW_SPAN_HZ, 1e-9);
}

TEST(FrequencyNavigation, PanMovesOneDivisionAndKeepsTheSpan) {
  const frequency_view lin{1000, 1000.0, 3000.0, frequency_axis::linear};
  const auto right = pan(lin, 1.0, FS);
  EXPECT_DOUBLE_EQ(right.low_frequency, 1200.0);
  EXPECT_DOUBLE_EQ(right.high_frequency, 3200.0);
  const auto left = pan(lin, -1.0, FS);
  EXPECT_DOUBLE_EQ(left.low_frequency, 800.0);
}

TEST(FrequencyNavigation, PanStopsAtTheEndsWithoutShrinking) {
  frequency_view v{1000, 20000.0, 23000.0, frequency_axis::linear};
  v = pan(v, 5.0, FS);
  EXPECT_DOUBLE_EQ(v.high_frequency, 24000.0);
  EXPECT_DOUBLE_EQ(v.low_frequency, 21000.0);
  frequency_view log{1000, 20.0, 2000.0, frequency_axis::logarithmic};
  log = pan(log, -10.0, FS);
  EXPECT_DOUBLE_EQ(log.low_frequency, 10.0);
  EXPECT_NEAR(log.high_frequency, 1000.0, 1e-9);
}

// FR-12: whatever the user clicks, the view stays valid.
TEST(FrequencyNavigation, RandomClicksNeverLeaveTheLimits) {
  std::mt19937 rng{28};
  std::uniform_int_distribution<int> action{0, 3};
  for (const double fs : {8000.0, 44100.0, 96000.0}) {
    for (const auto axis :
         {frequency_axis::linear, frequency_axis::logarithmic}) {
      frequency_view v = dsp::sanitize({1000, 0.0, fs / 2.0, axis}, fs);
      for (int i = 0; i < 500; ++i) {
        switch (action(rng)) {
          case 0:
            v = zoom(v, 1.0 / app::ZOOM_FACTOR, fs);
            break;
          case 1:
            v = zoom(v, app::ZOOM_FACTOR, fs);
            break;
          case 2:
            v = pan(v, 1.0, fs);
            break;
          default:
            v = pan(v, -1.0, fs);
            break;
        }
        expect_valid(v, fs);
        if (testing::Test::HasFailure()) {
          return;
        }
      }
    }
  }
}

}  // namespace
