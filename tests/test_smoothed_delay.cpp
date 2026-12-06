/* Pruebas del adaptador de retardo con crossfade.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: verificar los dos modos, ajustes y bypass sin valores inválidos.
 */

#include <gtest/gtest.h>

#include <array>
#include <cmath>

#include "dsp/smoothed_delay.h"

TEST(SmoothedDelayTest, DelayModeAndEnableChangesRemainFinite) {
  dsp::smoothed_delay delay;
  delay.prepare(1000, 16);
  std::array<float, 16> input{};
  std::array<float, 16> output{};
  input.fill(0.25F);
  delay.set_delay_ms(10.0F);
  delay.set_enabled(true);
  delay.process(input, output);
  delay.set_mode(dsp::delay_mode::echo);
  delay.set_delay_ms(20.0F);
  delay.set_alpha(0.7F);
  for (int i = 0; i < 6; ++i) delay.process(input, output);
  delay.set_enabled(false);
  delay.process(input, output);
  for (float sample : output) EXPECT_TRUE(std::isfinite(sample));
}
