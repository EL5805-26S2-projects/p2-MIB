/* Pruebas del promedio móvil: valor, validez mientras se llena la ventana,
 * cambio de longitud, retardo de fase lineal y reducción de ruido.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar el filtro que suaviza la señal del disparo y el
 * retardo (M - 1) / 2 que se compensa en el instante del cruce (M1-02).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <random>
#include <vector>

#include "dsp/moving_average.h"

// Without reserve() the filter behaves as M = 1: the output is the input.
TEST(MovingAverageTest, UnreservedFilterPassesTheInput) {
  dsp::moving_average f;
  EXPECT_TRUE(f.push(0.3f));
  EXPECT_FLOAT_EQ(f.value(), 0.3f);
  EXPECT_EQ(f.length(), 1u);
  EXPECT_DOUBLE_EQ(f.delay(), 0.0);
}

// The output is valid only once M samples are in, and then it is their
// mean: (1 + 2 + 3) / 3, then (2 + 3 + 4) / 3.
TEST(MovingAverageTest, AveragesTheLastMSamples) {
  dsp::moving_average f;
  f.reserve(8);
  f.set_length(3);
  EXPECT_FALSE(f.push(1.0f));
  EXPECT_FALSE(f.push(2.0f));
  EXPECT_TRUE(f.push(3.0f));
  EXPECT_FLOAT_EQ(f.value(), 2.0f);
  EXPECT_TRUE(f.push(4.0f));
  EXPECT_FLOAT_EQ(f.value(), 3.0f);
}

// set_length() clamps to [1, max_length()] and restarts the window.
TEST(MovingAverageTest, SetLengthClampsAndRestarts) {
  dsp::moving_average f;
  f.reserve(4);
  f.set_length(10);
  EXPECT_EQ(f.length(), 4u);
  f.set_length(0);
  EXPECT_EQ(f.length(), 1u);
  f.set_length(2);
  EXPECT_FALSE(f.push(5.0f));  // restarted: needs 2 samples again
  EXPECT_TRUE(f.push(7.0f));
  EXPECT_FLOAT_EQ(f.value(), 6.0f);
}

// The delay is (M - 1) / 2: a ramp x[n] = n gives y[n] = n - (M - 1) / 2.
TEST(MovingAverageTest, DelayIsHalfTheLengthMinusOne) {
  for (std::size_t m : {1u, 2u, 5u, 12u}) {
    dsp::moving_average f;
    f.reserve(16);
    f.set_length(m);
    for (int n = 0; n < 40; ++n) {
      if (f.push(static_cast<float>(n))) {
        EXPECT_NEAR(f.value(), n - f.delay(), 1e-4) << "M = " << m;
      }
    }
  }
}

// Averaging M samples divides the standard deviation of white noise by
// about sqrt(M) (16 -> a quarter).
TEST(MovingAverageTest, ReducesWhiteNoiseBySqrtM) {
  dsp::moving_average f;
  f.reserve(16);
  f.set_length(16);
  std::mt19937 rng(3);
  std::normal_distribution<float> noise(0.0f, 1.0f);
  double sum2 = 0.0;
  int count = 0;
  for (int n = 0; n < 200000; ++n) {
    if (f.push(noise(rng))) {
      sum2 += f.value() * f.value();
      ++count;
    }
  }
  EXPECT_NEAR(std::sqrt(sum2 / count), 0.25, 0.01);
}

// A sine with M = T / 40 keeps a gain of 0.999: the smoothing barely
// changes the level of the crossings.
TEST(MovingAverageTest, KeepsTheAmplitudeOfSlowSines) {
  const double period = 480.0;  // 100 Hz at 48 kHz
  dsp::moving_average f;
  f.reserve(16);
  f.set_length(12);  // period / 40
  float peak = 0.0f;
  for (int n = 0; n < 4800; ++n) {
    const auto x =
        static_cast<float>(std::sin(2.0 * std::numbers::pi * n / period));
    if (f.push(x)) {
      peak = std::max(peak, f.value());
    }
  }
  EXPECT_NEAR(peak, 0.999f, 1e-3f);
}
