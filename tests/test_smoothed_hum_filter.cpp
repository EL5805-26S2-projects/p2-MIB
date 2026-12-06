/* Pruebas del adaptador suavizado del filtro de red.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: verificar cambios seguros de configuración y bypass gradual.
 */

#include <gtest/gtest.h>

#include <array>
#include <cmath>

#include "dsp/smoothed_hum_filter.h"

TEST(SmoothedHumFilterTest, ReconfigurationAndBypassStayFinite) {
  dsp::smoothed_hum_filter filter;
  filter.prepare(8000, 128);
  std::array<float, 128> input{};
  std::array<float, 128> output{};
  for (std::size_t i = 0; i < input.size(); ++i) {
    input[i] = std::sin(2.0 * 3.141592653589793 * 50.0 * i / 8000.0);
  }
  filter.set_enabled(true);
  filter.process(input, output);
  filter.set_target_frequency(60.0F);
  filter.set_bandwidth_hz(4.0F);
  filter.process(input, output);
  filter.set_enabled(false);
  filter.process(input, output);
  for (float sample : output) EXPECT_TRUE(std::isfinite(sample));
}
