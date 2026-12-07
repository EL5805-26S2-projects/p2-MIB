/* Pruebas de la rampa de crossfade reutilizable.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: validar transiciones acotadas y monótonas del audio.
 */

#include <gtest/gtest.h>

#include "dsp/transition_mixer.h"

TEST(TransitionMixerTest, AdvancesAcrossUnitIntervalInPreparedSamples) {
  dsp::transition_mixer mixer(0.01);
  mixer.prepare(1000);
  mixer.start();
  EXPECT_FLOAT_EQ(mixer.next(), 0.1F);
  for (int i = 1; i < 10; ++i) static_cast<void>(mixer.next());
  EXPECT_FALSE(mixer.active());
  EXPECT_FLOAT_EQ(mixer.next(), 1.0F);
}

TEST(TransitionMixerTest, SupportsRampsInBothDirections) {
  dsp::transition_mixer mixer(0.004);
  mixer.prepare(1000);
  mixer.start(1.0F, 0.0F);
  EXPECT_FLOAT_EQ(mixer.next(), 0.75F);
  static_cast<void>(mixer.next());
  static_cast<void>(mixer.next());
  EXPECT_FLOAT_EQ(mixer.next(), 0.0F);
}
