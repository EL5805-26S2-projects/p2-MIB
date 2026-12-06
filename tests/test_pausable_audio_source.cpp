/* Pruebas de pausa, selección y contador de cuadros de la fuente adaptada.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: asegurar transporte sin tocar las clases de core.
 */

#include <gtest/gtest.h>
#include <sndfile.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <thread>

#include "app/pausable_audio_source.h"

TEST(PausableAudioSourceTest, UnderrunDoesNotAdvanceFilePosition) {
  auto routed = std::make_shared<dsp::routed_audio_source<float>>();
  app::pausable_audio_source source(routed);
  source.prepare(48000, 4);
  std::array<float, 4> microphone{0.1F, 0.2F, 0.3F, 0.4F};
  source.set_file_mode(true);

  const auto playing = source.next_block(microphone);
  EXPECT_EQ(playing.data(), microphone.data());
  EXPECT_EQ(source.playback_frames(), 0U);

  source.set_paused(true);
  const auto paused = source.next_block(microphone);
  EXPECT_EQ(paused.size(), microphone.size());
  for (float sample : paused) EXPECT_FLOAT_EQ(sample, 0.0F);
  EXPECT_EQ(source.playback_frames(), 0U);

  source.set_paused(false);
  source.set_file_mode(false);
  const auto microphone_input = source.next_block(microphone);
  EXPECT_EQ(microphone_input.data(), microphone.data());
  EXPECT_EQ(source.playback_frames(), 0U);
  EXPECT_EQ(source.sample_rate(), 48000U);
}

TEST(PausableAudioSourceTest, CountsFramesActuallyDeliveredFromFile) {
  const auto path =
      std::filesystem::temp_directory_path() / "p2_pausable_source_test.wav";
  SF_INFO info{};
  info.samplerate = 48000;
  info.channels = 1;
  info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;
  SNDFILE* file = sf_open(path.c_str(), SFM_WRITE, &info);
  ASSERT_NE(file, nullptr);
  std::array<float, 16> samples{};
  const sf_count_t written =
      sf_writef_float(file, samples.data(), samples.size());
  sf_close(file);
  ASSERT_EQ(written, static_cast<sf_count_t>(samples.size()));

  auto routed = std::make_shared<dsp::routed_audio_source<float>>();
  app::pausable_audio_source source(routed);
  source.prepare(48000, 4);
  source.start();
  source.load_file(path);
  std::array<float, 4> microphone{0.1F, 0.2F, 0.3F, 0.4F};
  bool received_file_block = false;
  for (int attempt = 0; attempt < 100 && !received_file_block; ++attempt) {
    const auto block = source.next_block(microphone);
    received_file_block = block.data() != microphone.data();
    if (!received_file_block)
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  const auto counted_frames = source.playback_frames();
  source.set_paused(true);
  const auto paused_block = source.next_block(microphone);
  bool silence = true;
  for (float sample : paused_block) silence = silence && sample == 0.0F;
  const auto frames_during_pause = source.playback_frames();
  source.stop_playback();
  source.stop();
  std::filesystem::remove(path);

  EXPECT_TRUE(received_file_block);
  EXPECT_EQ(counted_frames, 4U);
  EXPECT_TRUE(silence);
  EXPECT_EQ(frames_during_pause, counted_frames);
}

TEST(PausableAudioSourceTest, StopClearsFileModePauseAndPosition) {
  auto routed = std::make_shared<dsp::routed_audio_source<float>>();
  app::pausable_audio_source source(routed);
  source.prepare(44100, 8);
  source.set_file_mode(true);
  source.set_paused(true);
  source.reset_playback_frames();
  source.stop_playback();
  EXPECT_FALSE(source.file_mode());
  EXPECT_FALSE(source.paused());
  EXPECT_EQ(source.playback_frames(), 0U);
}
