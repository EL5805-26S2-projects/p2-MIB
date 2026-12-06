/* Adaptador de fuente para pausa, selección de micrófono y posición.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: añadir transporte de archivo en aplicación sin tocar core.
 */

#ifndef APP_PAUSABLE_AUDIO_SOURCE_H
#define APP_PAUSABLE_AUDIO_SOURCE_H

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "core/audio_source.h"

namespace app {

class pausable_audio_source final : public dsp::audio_source<float> {
 public:
  explicit pausable_audio_source(
      std::shared_ptr<dsp::routed_audio_source<float>> source);

  void prepare(std::size_t sample_rate, std::size_t block_size) override;
  std::span<const float> next_block(std::span<const float> hw_in) override;

  void start();
  void stop();
  void load_file(const std::filesystem::path& path);
  void play_file_next(const std::filesystem::path& path);
  void play_file_now(const std::filesystem::path& path);
  void set_file_mode(bool enabled) noexcept;
  void set_paused(bool paused) noexcept;
  void stop_playback();
  void reset_playback_frames() noexcept;

  [[nodiscard]] bool file_mode() const noexcept;
  [[nodiscard]] bool paused() const noexcept;
  [[nodiscard]] std::size_t playback_frames() const noexcept;
  [[nodiscard]] std::size_t sample_rate() const noexcept;
  [[nodiscard]] std::string current_file() const;

 private:
  std::shared_ptr<dsp::routed_audio_source<float>> source_;
  std::vector<float> silence_;
  std::atomic<bool> file_mode_{false};
  std::atomic<bool> paused_{false};
  std::atomic<std::size_t> playback_frames_{0};
  std::atomic<std::size_t> sample_rate_{0};
};

}  // namespace app

#endif  // APP_PAUSABLE_AUDIO_SOURCE_H
