/**
 * @file test_audio_source.cpp
 * @brief Unit tests of the routed audio source (file or microphone).
 * @version v0.2.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <span>
#include <thread>
#include <vector>

#include "core/audio_source.h"
#include "wav_test_utils.h"

namespace {

using source_t = dsp::routed_audio_source<float>;
using test_utils::temp_file;
using test_utils::write_wav;

constexpr std::size_t RATE = 48000;
constexpr std::size_t BLOCK = 64;

/// Longest wait for the reader thread in these tests.
constexpr auto TIMEOUT = std::chrono::seconds(5);

TEST(AudioSourceTest, MicrophoneIsTheFallbackByDefault) {
  source_t source;
  source.prepare(RATE, BLOCK);
  source.set_use_file(true);  // file mode, but no file: underrun
  const std::vector<float> mic(BLOCK, 0.5f);
  const auto block = source.next_block(mic);
  EXPECT_EQ(block.data(), mic.data());
}

TEST(AudioSourceTest, SilenceReplacesTheMicrophoneWhenRequested) {
  source_t source;
  source.prepare(RATE, BLOCK);
  source.set_use_file(true);
  source.set_mic_fallback(false);
  const std::vector<float> mic(BLOCK, 0.5f);
  const auto block = source.next_block(mic);
  ASSERT_EQ(block.size(), BLOCK);
  EXPECT_TRUE(std::all_of(block.begin(), block.end(),
                          [](float s) { return s == 0.0f; }));
}

TEST(AudioSourceTest, PlaybackNotFinishedWhileAFileIsQueued) {
  temp_file file("x.wav");
  write_wav(file.path(), std::vector<float>(BLOCK, 0.25f), 1, RATE);
  source_t source;
  source.prepare(RATE, BLOCK);
  source.load_file(file.path());
  // The worker has not even started: the file is still in the playlist.
  EXPECT_FALSE(source.file_playback_finished());
}

TEST(AudioSourceTest, PlaybackFinishesAfterTheWholeFileWasDelivered) {
  // Boundary: a length that is not a multiple of the block size.
  constexpr std::size_t LENGTH = 1000;
  std::vector<float> x(LENGTH);
  for (std::size_t n = 0; n < LENGTH; ++n) {
    x[n] = static_cast<float>(n + 1) * 1.0e-3f;
  }
  temp_file file("x.wav");
  write_wav(file.path(), x, 1, RATE);

  source_t source;
  source.prepare(RATE, BLOCK);
  source.set_mic_fallback(false);
  source.load_file(file.path());
  source.start();

  // Act as the audio thread until the source says the file is over.
  const std::vector<float> mic(BLOCK, 0.0f);
  std::vector<float> delivered;
  const auto deadline = std::chrono::steady_clock::now() + TIMEOUT;
  while (!source.file_playback_finished() &&
         std::chrono::steady_clock::now() < deadline) {
    const auto block = source.next_block(mic);
    delivered.insert(delivered.end(), block.begin(), block.end());
    std::this_thread::sleep_for(std::chrono::microseconds(200));
  }
  source.stop();

  ASSERT_TRUE(source.file_playback_finished()) << "timed out";
  // Leading silence (before the first decoded block) is fine; after it,
  // the whole file must have been delivered, in order.
  const auto first = std::find_if(delivered.begin(), delivered.end(),
                                  [](float s) { return s != 0.0f; });
  ASSERT_GE(static_cast<std::size_t>(delivered.end() - first), LENGTH);
  for (std::size_t n = 0; n < LENGTH; ++n) {
    EXPECT_NEAR(first[static_cast<std::ptrdiff_t>(n)], x[n], 1.0e-6f)
        << "sample " << n;
  }
}

TEST(AudioSourceTest, DeliveredBlockStaysIntactDuringItsPeriod) {
  // Regression: the block returned by next_block() must not be reused by
  // the reader while the pipeline still processes it.  The worker refills
  // free slots within half a period, so waiting a few periods is enough
  // to catch an early release.
  constexpr std::size_t LENGTH = 100 * BLOCK;
  std::vector<float> x(LENGTH);
  for (std::size_t n = 0; n < LENGTH; ++n) {
    x[n] = static_cast<float>(n + 1) * 1.0e-5f;
  }
  temp_file file("x.wav");
  write_wav(file.path(), x, 1, RATE);

  source_t source;
  source.prepare(RATE, BLOCK);
  source.set_mic_fallback(false);
  source.load_file(file.path());
  source.start();

  const std::vector<float> mic(BLOCK, 0.0f);
  std::span<const float> block = source.next_block(mic);
  const auto deadline = std::chrono::steady_clock::now() + TIMEOUT;
  while (block.front() == 0.0f && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    block = source.next_block(mic);  // until the first decoded block
  }
  ASSERT_NE(block.front(), 0.0f) << "timed out";
  const std::vector<float> copy(block.begin(), block.end());
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  const std::vector<float> later(block.begin(), block.end());
  source.stop();

  EXPECT_EQ(later, copy);
}

}  // namespace
