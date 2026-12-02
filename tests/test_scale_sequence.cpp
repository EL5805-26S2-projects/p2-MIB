/* Pruebas de la secuencia 1-2-5: valores exactos de los rangos del
 * osciloscopio y del analizador, más cercano en escala logarítmica,
 * búsquedas, vecinos y límites inválidos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que las escalas siguen exactamente la secuencia
 * 1-2-5 de FR-5 (M1-06, M1-08).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "dsp/scale_sequence.h"

namespace {

/// Expects the sequence to hold exactly @p expected (compared with ==).
void expect_values(const dsp::scale_sequence& s,
                   const std::vector<double>& expected) {
  ASSERT_EQ(s.size(), expected.size());
  for (std::size_t i = 0; i < expected.size(); ++i) {
    EXPECT_EQ(s.at(i), expected[i]) << "i = " << i;
  }
}

}  // namespace

// Horizontal scale of the oscilloscope: 10 us/div to 1 s/div, 16 values
// equal to their decimal literals.
TEST(ScaleSequenceTest, OscilloscopeTimeBase) {
  const dsp::scale_sequence s(10e-6, 1.0);
  expect_values(s, {10e-6, 20e-6, 50e-6, 100e-6, 200e-6, 500e-6, 1e-3, 2e-3,
                    5e-3, 10e-3, 20e-3, 50e-3, 100e-3, 200e-3, 500e-3, 1.0});
}

// Vertical scale: 1 mFS/div to 1 FS/div, 10 values.
TEST(ScaleSequenceTest, OscilloscopeVerticalScale) {
  const dsp::scale_sequence s(1e-3, 1.0);
  expect_values(s, {0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0});
}

// dB/div of the analyzer: 1 to 20, 5 values.
TEST(ScaleSequenceTest, AnalyzerDecibelsPerDivision) {
  expect_values(dsp::scale_sequence(1.0, 20.0), {1.0, 2.0, 5.0, 10.0, 20.0});
}

// Limits that are not 1-2-5 values keep only the values inside them.
TEST(ScaleSequenceTest, LimitsInsideDecades) {
  expect_values(dsp::scale_sequence(3.0, 40.0), {5.0, 10.0, 20.0});
}

// Invalid limits, or a range without any 1-2-5 value, throw.
TEST(ScaleSequenceTest, RejectsInvalidLimits) {
  EXPECT_THROW(dsp::scale_sequence(0.0, 1.0), std::invalid_argument);
  EXPECT_THROW(dsp::scale_sequence(-1.0, 1.0), std::invalid_argument);
  EXPECT_THROW(dsp::scale_sequence(2.0, 1.0), std::invalid_argument);
  EXPECT_THROW(dsp::scale_sequence(3.0, 4.0), std::invalid_argument);
  EXPECT_THROW(dsp::scale_sequence(1.0, INFINITY), std::invalid_argument);
}

// Nearest on a logarithmic scale: 3 -> 2 (ratio 1.5 < 1.67), 4 -> 5,
// below the first -> first, above the last -> last, invalid -> first.
TEST(ScaleSequenceTest, NearestByRatio) {
  const dsp::scale_sequence s(1.0, 100.0);
  EXPECT_DOUBLE_EQ(s.nearest(3.0), 2.0);
  EXPECT_DOUBLE_EQ(s.nearest(4.0), 5.0);
  EXPECT_DOUBLE_EQ(s.nearest(7.0), 5.0);
  EXPECT_DOUBLE_EQ(s.nearest(8.0), 10.0);
  EXPECT_DOUBLE_EQ(s.nearest(0.1), 1.0);
  EXPECT_DOUBLE_EQ(s.nearest(1e6), 100.0);
  EXPECT_DOUBLE_EQ(s.nearest(-3.0), 1.0);
  EXPECT_DOUBLE_EQ(s.nearest(std::nan("")), 1.0);
}

// Smallest value >= x and largest <= x, clamped at the ends.
TEST(ScaleSequenceTest, AtLeastAndAtMost) {
  const dsp::scale_sequence s(1e-3, 1.0);
  EXPECT_DOUBLE_EQ(s.at(s.index_at_least(0.0031)), 0.005);
  EXPECT_DOUBLE_EQ(s.at(s.index_at_least(0.005)), 0.005);
  EXPECT_DOUBLE_EQ(s.at(s.index_at_most(0.0031)), 0.002);
  EXPECT_DOUBLE_EQ(s.at(s.index_at_least(7.0)), 1.0);
  EXPECT_DOUBLE_EQ(s.at(s.index_at_most(1e-6)), 0.001);
}

// next() and previous() step from the nearest value and stop at the ends,
// like the + and - buttons of a scale control.
TEST(ScaleSequenceTest, NextAndPrevious) {
  const dsp::scale_sequence s(10e-6, 1.0);
  EXPECT_DOUBLE_EQ(s.next(1e-3), 2e-3);
  EXPECT_DOUBLE_EQ(s.previous(1e-3), 500e-6);
  EXPECT_DOUBLE_EQ(s.next(1.0), 1.0);
  EXPECT_DOUBLE_EQ(s.previous(10e-6), 10e-6);
}

// contains() is exact: literals of the sequence are found, others not.
TEST(ScaleSequenceTest, ContainsIsExact) {
  const dsp::scale_sequence s(1e-3, 1.0);
  EXPECT_TRUE(s.contains(0.005));
  EXPECT_TRUE(s.contains(0.2));
  EXPECT_FALSE(s.contains(0.3));
  EXPECT_FALSE(s.contains(0.0050001));
}
