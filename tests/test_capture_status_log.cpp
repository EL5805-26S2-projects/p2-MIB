/* Pruebas unitarias del registro CSV de estado de captura.
 *
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: validar el archivo de mediciones que automatiza M5-04.
 */

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "app/capture_status_log.h"

namespace {

std::filesystem::path unique_temp_path() {
  const auto stamp =
      std::chrono::steady_clock::now().time_since_epoch().count();
  return std::filesystem::temp_directory_path() /
         ("pds_capture_status_" + std::to_string(stamp) + ".csv");
}

}  // namespace

TEST(CaptureStatusLogTest, WritesHeaderAndSnapshots) {
  const auto path = unique_temp_path();
  {
    app::capture_status_log log(path, 48000, 128);
    log.record(1000, 0, true, 2);
    log.record(2000, 16, false, 0);
  }

  std::ifstream input(path);
  ASSERT_TRUE(input.good());
  std::string line;
  ASSERT_TRUE(std::getline(input, line));
  EXPECT_EQ(line,
            "sample_rate,block_size,elapsed_ms,processed_frames,"
            "dropped_frames,counts_xruns,xruns");
  ASSERT_TRUE(std::getline(input, line));
  EXPECT_NE(line.find("48000,128,"), std::string::npos);
  EXPECT_NE(line.find(",1000,0,1,2"), std::string::npos);
  ASSERT_TRUE(std::getline(input, line));
  EXPECT_NE(line.find("48000,128,"), std::string::npos);
  EXPECT_NE(line.find(",2000,16,0,0"), std::string::npos);
  std::filesystem::remove(path);
}

TEST(CaptureStatusLogTest, RejectsUnwritablePath) {
  const auto path = std::filesystem::temp_directory_path() /
                    "pds_capture_log_directory_that_does_not_exist" /
                    "capture.csv";
  EXPECT_THROW([&path] { app::capture_status_log log(path, 48000, 128); }(),
               std::runtime_error);
}
