/* Registro opcional de contadores de captura desde el hilo de GUI.
 *
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: automatizar la recolección de pérdidas y xruns para M5-04 sin
 *   ejecutar E/S en el callback de audio.
 */

#ifndef APP_CAPTURE_STATUS_LOG_H
#define APP_CAPTURE_STATUS_LOG_H

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>

namespace app {

class capture_status_log {
 public:
  explicit capture_status_log(const std::filesystem::path& path,
                              std::size_t sample_rate, std::size_t block_size);

  void record(std::size_t processed_frames, std::size_t dropped_frames,
              bool counts_xruns, std::size_t xruns);

 private:
  std::size_t sample_rate_;
  std::size_t block_size_;
  std::chrono::steady_clock::time_point started_;
  std::ofstream output_;
};

}  // namespace app

#endif  // APP_CAPTURE_STATUS_LOG_H
