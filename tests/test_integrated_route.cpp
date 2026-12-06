/* Prueba de la ruta completa elegida por main.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: verificar orden, cantidad de etapas y extremos A/B.
 */

#include <gtest/gtest.h>

#include <memory>

#include "acquisition/frame_queue.h"
#include "app/integrated_route.h"

TEST(IntegratedRouteTest, RegistersTapHumEqualizerVolumeDelayAndOutput) {
  dsp::audio_pipeline<float> pipeline;
  auto queue = std::make_shared<acquisition::frame_queue>();
  const auto route = app::build_integrated_route(pipeline, queue);
  EXPECT_EQ(pipeline.size(), 6U);
  EXPECT_NE(route.tap_a, nullptr);
  EXPECT_NE(route.hum, nullptr);
  EXPECT_NE(route.equalizer, nullptr);
  EXPECT_NE(route.volume, nullptr);
  EXPECT_NE(route.delay, nullptr);
  EXPECT_NE(route.tap_b, nullptr);
}
