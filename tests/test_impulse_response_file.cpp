/**
 * @file test_impulse_response_file.cpp
 * @brief Unit tests of reading and writing impulse response files.
 * @version v0.3.1
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/impulse_response_file.h"
#include "wav_test_utils.h"

namespace {

using test_utils::temp_file;
using test_utils::write_wav;

constexpr std::size_t RATE = 48000;

TEST(ImpulseResponseFileTest, ReadsFloatSamplesExactly) {
  // Values outside [-1, 1] on purpose: inverse filters may have gain
  // above one, and a float file must not be clipped or rescaled.
  const std::vector<float> h{3.5f, -0.25f, 1.0e-7f, -2.0f, 0.0f};
  temp_file file("h.wav");
  write_wav(file.path(), h, 1, RATE);

  const dsp::impulse_response ir = dsp::read_impulse_response(file.path());

  EXPECT_EQ(ir.samples, h);
}

TEST(ImpulseResponseFileTest, ReportsSampleRate) {
  constexpr std::size_t OTHER_RATE = 44100;
  temp_file file("h.wav");
  write_wav(file.path(), {1.0f}, 1, OTHER_RATE);

  EXPECT_EQ(dsp::read_impulse_response(file.path()).sample_rate, OTHER_RATE);
}

TEST(ImpulseResponseFileTest, SingleTapIsValid) {
  // Boundary: the shortest FIR, an impulse.
  temp_file file("h.wav");
  write_wav(file.path(), {1.0f}, 1, RATE);

  EXPECT_EQ(dsp::read_impulse_response(file.path()).samples.size(), 1u);
}

TEST(ImpulseResponseFileTest, RejectsMultichannelFile) {
  temp_file file("h.wav");
  write_wav(file.path(), {1.0f, 0.5f, 0.0f, 0.0f}, 2, RATE);

  EXPECT_THROW((void)dsp::read_impulse_response(file.path()),
               std::runtime_error);
}

TEST(ImpulseResponseFileTest, RejectsEmptyFile) {
  // Boundary: a valid WAV header with no frames.
  temp_file file("h.wav");
  write_wav(file.path(), {}, 1, RATE);

  EXPECT_THROW((void)dsp::read_impulse_response(file.path()),
               std::runtime_error);
}

TEST(ImpulseResponseFileTest, RejectsMissingFile) {
  temp_file file("missing.wav");

  EXPECT_THROW((void)dsp::read_impulse_response(file.path()),
               std::runtime_error);
}

TEST(ImpulseResponseFileTest, ErrorNamesTheFile) {
  temp_file file("missing.wav");

  try {
    (void)dsp::read_impulse_response(file.path());
    FAIL() << "no exception thrown";
  } catch (const std::runtime_error& e) {
    EXPECT_NE(std::string(e.what()).find(file.path().string()),
              std::string::npos);
  }
}

TEST(ImpulseResponseFileTest, WriteThenReadRoundTripsExactly) {
  // Gains above one on purpose: inverse filters need them unclipped.
  const dsp::impulse_response h{{2.5f, -0.75f, 1.0e-7f, 0.0f}, RATE};
  temp_file file("h.wav");

  dsp::write_impulse_response(file.path(), h);
  const dsp::impulse_response back = dsp::read_impulse_response(file.path());

  EXPECT_EQ(back.samples, h.samples);
  EXPECT_EQ(back.sample_rate, h.sample_rate);
}

TEST(ImpulseResponseFileTest, WriteReplacesAnExistingFile) {
  temp_file file("h.wav");
  dsp::write_impulse_response(file.path(), {{1.0f, 2.0f, 3.0f}, RATE});
  dsp::write_impulse_response(file.path(), {{4.0f}, RATE});

  EXPECT_EQ(dsp::read_impulse_response(file.path()).samples,
            std::vector<float>{4.0f});
}

TEST(ImpulseResponseFileTest, WriteRejectsAnEmptyResponse) {
  temp_file file("h.wav");
  EXPECT_THROW(dsp::write_impulse_response(file.path(), {{}, RATE}),
               std::invalid_argument);
  EXPECT_FALSE(std::filesystem::exists(file.path()));
}

TEST(ImpulseResponseFileTest, WriteRejectsAZeroRate) {
  temp_file file("h.wav");
  EXPECT_THROW(dsp::write_impulse_response(file.path(), {{1.0f}, 0}),
               std::invalid_argument);
}

TEST(ImpulseResponseFileTest, WriteErrorNamesTheFile) {
  const std::filesystem::path path = "/nonexistent_dir_pds/h.wav";
  try {
    dsp::write_impulse_response(path, {{1.0f}, RATE});
    FAIL() << "no exception thrown";
  } catch (const std::runtime_error& e) {
    EXPECT_NE(std::string(e.what()).find(path.string()), std::string::npos);
  }
}

}  // namespace
