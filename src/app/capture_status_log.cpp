/* Implementación del registro de métricas de captura en CSV.
 *
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: guardar muestras procesadas, descartes y xruns para M5-04;
 *   esta clase se invoca desde la GUI, nunca desde el callback.
 */

#include "app/capture_status_log.h"

#include <stdexcept>

namespace app {

capture_status_log::capture_status_log(const std::filesystem::path& path,
                                       std::size_t sample_rate,
                                       std::size_t block_size)
    : sample_rate_(sample_rate),
      block_size_(block_size),
      started_(std::chrono::steady_clock::now()),
      output_(path, std::ios::out | std::ios::trunc) {
  if (!output_) {
    throw std::runtime_error("Cannot open capture log: " + path.string());
  }
  output_ << "sample_rate,block_size,elapsed_ms,processed_frames,"
             "dropped_frames,counts_xruns,xruns\n";
  output_.flush();
}

void capture_status_log::record(std::size_t processed_frames,
                                std::size_t dropped_frames, bool counts_xruns,
                                std::size_t xruns) {
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - started_)
                           .count();
  output_ << sample_rate_ << ',' << block_size_ << ',' << elapsed << ','
          << processed_frames << ',' << dropped_frames << ','
          << (counts_xruns ? 1 : 0) << ',' << xruns << '\n';
  output_.flush();
}

}  // namespace app
