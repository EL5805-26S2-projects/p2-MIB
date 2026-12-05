/* Pruebas del mapeo dBFS y del mapa de color del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #41 (FR-19): verificar extremos, rango configurable y colores
 * del mapa viridis.
 */

#include <gtest/gtest.h>

#include <cmath>

#include "ui/spectrogram_color_map.h"

TEST(SpectrogramColorMapTest, ConvertsAmplitudeToDbfs) {
  EXPECT_DOUBLE_EQ(gui::magnitude_to_dbfs(1.0f), 0.0);
  EXPECT_NEAR(gui::magnitude_to_dbfs(0.1f), -20.0, 1e-5);
  EXPECT_TRUE(std::isinf(gui::magnitude_to_dbfs(0.0f)));
}

TEST(SpectrogramColorMapTest, MapsConfigurableRangeToColorEndpoints) {
  EXPECT_DOUBLE_EQ(gui::dbfs_position(-80.0, 0.0, 80.0), 0.0);
  EXPECT_DOUBLE_EQ(gui::dbfs_position(0.0, 0.0, 80.0), 1.0);
  EXPECT_DOUBLE_EQ(gui::dbfs_position(-100.0, 0.0, 100.0), 0.0);
  EXPECT_DOUBLE_EQ(gui::dbfs_position(-40.0, 0.0, 100.0), 0.6);
}

TEST(SpectrogramColorMapTest, ViridisHasStablePerceptualEndpoints) {
  const gui::viridis_color_map map;
  const gui::rgb_color low = map.color_at(0.0);
  const gui::rgb_color high = map.color_at(1.0);
  EXPECT_EQ(low.red, 68);
  EXPECT_EQ(low.green, 1);
  EXPECT_EQ(low.blue, 84);
  EXPECT_EQ(high.red, 253);
  EXPECT_EQ(high.green, 231);
  EXPECT_EQ(high.blue, 37);
  EXPECT_EQ(map.color_at(-1.0).red, low.red);
  EXPECT_EQ(map.color_at(2.0).blue, high.blue);
}
