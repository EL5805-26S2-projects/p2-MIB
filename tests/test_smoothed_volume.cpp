/* Pruebas del volumen con transiciones suaves.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: verificar rampas de ganancia y bypass del adaptador.
 */

#include <gtest/gtest.h>

#include <array>

#include "dsp/smoothed_volume.h"

TEST(SmoothedVolumeTest, GainAndBypassChangesAreGradual) {
  dsp::smoothed_volume volume;
  volume.prepare(1000, 16);
  std::array<float, 16> input{};
  std::array<float, 16> output{};
  input.fill(1.0F);

  volume.process(input, output);
  volume.set_gain_db(-20.0F);
  volume.process(input, output);
  EXPECT_GT(output.front(), 0.7F);
  EXPECT_LT(output.back(), output.front());
  EXPECT_NEAR(output.back(), 0.1F, 0.02F);

  volume.set_enabled(false);
  volume.process(input, output);
  EXPECT_LT(output.front(), 0.2F);
  EXPECT_GT(output.back(), output.front());
  EXPECT_NEAR(output.back(), 0.82F, 0.02F);
  volume.process(input, output);
  EXPECT_NEAR(output.back(), 1.0F, 0.02F);
}
