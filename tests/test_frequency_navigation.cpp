/* Pruebas de la posición de las frecuencias en la pantalla del analizador,
 * en eje lineal y logarítmico.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), decisión 5: probar sin Qt el mapeo de la
 * pantalla.
 */

#include <gtest/gtest.h>

#include "app/frequency_navigation.h"

namespace {

using app::frequency_at;
using app::frequency_fraction;
using dsp::frequency_view;
using instruments::frequency_axis;

TEST(FrequencyNavigation, FractionIsUniformOnTheScaleOfTheAxis) {
  const frequency_view lin{1000, 1000.0, 3000.0, frequency_axis::linear};
  EXPECT_DOUBLE_EQ(frequency_fraction(1000.0, lin), 0.0);
  EXPECT_DOUBLE_EQ(frequency_fraction(2000.0, lin), 0.5);
  EXPECT_DOUBLE_EQ(frequency_fraction(3000.0, lin), 1.0);
  const frequency_view log{1000, 10.0, 10000.0, frequency_axis::logarithmic};
  EXPECT_NEAR(frequency_fraction(100.0, log), 1.0 / 3.0, 1e-12);
  EXPECT_NEAR(frequency_at(2.0 / 3.0, log), 1000.0, 1e-9);
}

}  // namespace
