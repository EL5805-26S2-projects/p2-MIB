/**
 * @file test_audio_file_reader.cpp
 * @brief Unit tests of the asynchronous audio file reader.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <thread>
#include <vector>

#include "core/audio_file_reader.h"
#include "wav_test_utils.h"

namespace {

using dsp::audio_file_reader;
using test_utils::temp_file;
using test_utils::write_wav;

constexpr std::size_t BLOCK = 64;
constexpr auto TIMEOUT = std::chrono::seconds(10);

/// Plays @p file through a reader at @p rate, acting as the audio thread,
/// and returns every delivered sample (including the zero-filled end).
std::vector<float> play(const temp_file& file, std::size_t rate) {
  audio_file_reader reader;
  reader.init(BLOCK, rate);
  EXPECT_TRUE(reader.append_file(file.path()));
  reader.start();
  std::vector<float> delivered;
  const auto deadline = std::chrono::steady_clock::now() + TIMEOUT;
  while (reader.busy() && std::chrono::steady_clock::now() < deadline) {
    if (auto* block = reader.next_block()) {
      delivered.insert(delivered.end(), block->float_data.begin(),
                       block->float_data.end());
      block->status.store(audio_file_reader::Status::Garbage,
                          std::memory_order_release);
    } else {
      std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
  }
  reader.stop();
  EXPECT_FALSE(reader.busy()) << "timed out";
  return delivered;
}

TEST(AudioFileReaderTest, EqualRatesDeliverTheFileExactly) {
  std::vector<float> x(10 * BLOCK + 17);
  for (std::size_t n = 0; n < x.size(); ++n) {
    x[n] = static_cast<float>(n + 1) * 1.0e-4f;
  }
  temp_file file("x.wav");
  write_wav(file.path(), x, 1, 48000);

  const std::vector<float> y = play(file, 48000);

  ASSERT_GE(y.size(), x.size());
  EXPECT_EQ(std::vector<float>(y.begin(), y.begin() + x.size()), x);
}

TEST(AudioFileReaderTest, ResampledFileKeepsItsDuration) {
  // Regression: one second at 44.1 kHz must last 48000 samples at 48 kHz.
  // The reader restarted its read position at every block and lost
  // 0.3 % of the file.  A constant signal makes the duration visible:
  // count the samples above half its level.
  temp_file file("x.wav");
  write_wav(file.path(), std::vector<float>(44100, 0.5f), 1, 44100);

  const std::vector<float> y = play(file, 48000);

  const auto loud =
      std::count_if(y.begin(), y.end(), [](float s) { return s > 0.25f; });
  EXPECT_NEAR(static_cast<double>(loud), 48000.0, 2.0);
}

TEST(AudioFileReaderTest, StereoFilesAreDownmixed) {
  temp_file file("x.wav");
  write_wav(file.path(), {1.0f, 0.0f, 0.5f, 0.5f}, 2, 48000);

  const std::vector<float> y = play(file, 48000);

  ASSERT_GE(y.size(), 2u);
  EXPECT_FLOAT_EQ(y[0], 0.5f);
  EXPECT_FLOAT_EQ(y[1], 0.5f);
}

}  // namespace
