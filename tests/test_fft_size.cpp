/* Pruebas de la regla de tamaño de las FFT.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 5. Verificar que el tamaño es el menor con
 * factores 2, 3, 5 y 7 (y par para la FFT real).
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>

#include "dsp/fft_size.h"

namespace {

bool only_small_factors(std::size_t n) {
  for (std::size_t f : {2u, 3u, 5u, 7u}) {
    while (n % f == 0) n /= f;
  }
  return n == 1;
}

TEST(FftSize, SmallInputs) {
  EXPECT_EQ(dsp::fft_size(0), 1u);
  EXPECT_EQ(dsp::fft_size(1), 1u);
  EXPECT_EQ(dsp::fft_size(11), 12u);
  EXPECT_EQ(dsp::real_fft_size(0), 2u);
  EXPECT_EQ(dsp::real_fft_size(1), 2u);
  EXPECT_EQ(dsp::real_fft_size(7), 8u);
  EXPECT_EQ(dsp::real_fft_size(9), 10u);
}

TEST(FftSize, IsTheSmallestSmoothSizeAtLeastN) {
  for (std::size_t n = 1; n <= 5000; ++n) {
    const std::size_t m = dsp::fft_size(n);
    ASSERT_GE(m, n);
    ASSERT_TRUE(only_small_factors(m)) << m;
    for (std::size_t k = n; k < m; ++k) {
      ASSERT_FALSE(only_small_factors(k)) << "n=" << n << " k=" << k;
    }
  }
}

TEST(FftSize, RealSizeIsTheSmallestEvenSmoothSizeAtLeastN) {
  for (std::size_t n = 1; n <= 5000; ++n) {
    const std::size_t m = dsp::real_fft_size(n);
    ASSERT_GE(m, n);
    ASSERT_EQ(m % 2, 0u) << m;
    ASSERT_TRUE(only_small_factors(m)) << m;
    for (std::size_t k = n; k < m; ++k) {
      ASSERT_FALSE(k % 2 == 0 && only_small_factors(k))
          << "n=" << n << " k=" << k;
    }
  }
}

TEST(FftSize, SizesOfTheStudyScenarios) {
  // Sizes measured in step 9 (resultados/planificacion.txt).
  EXPECT_EQ(dsp::real_fft_size(4 * 84000), 336000u);
  EXPECT_EQ(dsp::real_fft_size(4 * 168000), 672000u);
  EXPECT_EQ(dsp::fft_size(84000 + 1001 - 1), 85050u);
  EXPECT_EQ(dsp::fft_size(168000 + 2002 - 1), 170100u);
}

}  // namespace
