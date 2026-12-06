/* Pruebas del ecualizador con transición entre curvas.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: verificar ajustes de banda, bypass y salida finita.
 */

#include <gtest/gtest.h>

#include <array>
#include <cmath>

#include "dsp/smoothed_equalizer.h"

TEST(SmoothedEqualizerTest, BandAndBypassChangesRemainFinite) {
  dsp::smoothed_equalizer equalizer;
  equalizer.prepare(8000, 64);
  std::array<float, 64> input{};
  std::array<float, 64> output{};
  for (std::size_t i = 0; i < input.size(); ++i) {
    input[i] = std::sin(2.0 * 3.141592653589793 * 125.0 * i / 8000.0);
  }
  equalizer.set_enabled(true);
  equalizer.set_band_gain_db(2, 8.0F);
  equalizer.process(input, output);
  EXPECT_FLOAT_EQ(equalizer.get_band_gain_db(2), 8.0F);
  equalizer.set_enabled(false);
  equalizer.process(input, output);
  for (float sample : output) EXPECT_TRUE(std::isfinite(sample));
}
