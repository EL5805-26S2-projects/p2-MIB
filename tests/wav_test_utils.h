/**
 * @file wav_test_utils.h
 * @brief Temporary WAV files for unit tests that read audio files.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#ifndef WAV_TEST_UTILS_H
#define WAV_TEST_UTILS_H

#include <gtest/gtest.h>
#include <sndfile.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace test_utils {

/// A file in the temporary directory, removed when the test ends.  Its
/// name includes the running test, so parallel tests never collide.
class temp_file {
 public:
  explicit temp_file(const std::string& name)
      : path_(std::filesystem::temp_directory_path() /
              (std::string("pds_test_") +
               ::testing::UnitTest::GetInstance()->current_test_info()->name() +
               "_" + name)) {}
  ~temp_file() {
    std::error_code ignored;
    std::filesystem::remove(path_, ignored);
  }
  temp_file(const temp_file&) = delete;
  temp_file& operator=(const temp_file&) = delete;

  [[nodiscard]] const std::filesystem::path& path() const noexcept {
    return path_;
  }

 private:
  std::filesystem::path path_;
};

/// Writes @p frames (interleaved) as a 32-bit float WAV file.
inline void write_wav(const std::filesystem::path& path,
                      const std::vector<float>& frames, int channels,
                      std::size_t rate) {
  SF_INFO info{};
  info.samplerate = static_cast<int>(rate);
  info.channels = channels;
  info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
  SNDFILE* file = sf_open(path.c_str(), SFM_WRITE, &info);
  ASSERT_NE(file, nullptr) << sf_strerror(nullptr);
  const auto count = static_cast<sf_count_t>(frames.size() / channels);
  EXPECT_EQ(sf_writef_float(file, frames.data(), count), count);
  sf_close(file);
}

}  // namespace test_utils

#endif  // WAV_TEST_UTILS_H
