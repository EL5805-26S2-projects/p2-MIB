/* Implementación del adaptador de transporte de la fuente de audio.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: pausa y progreso lock-free en la ruta de adquisición.
 */

#include "app/pausable_audio_source.h"

#include <stdexcept>
#include <utility>

namespace app {

pausable_audio_source::pausable_audio_source(
    std::shared_ptr<dsp::routed_audio_source<float>> source)
    : source_(std::move(source)) {
  if (!source_) {
    throw std::invalid_argument("pausable_audio_source: missing source");
  }
}

void pausable_audio_source::prepare(std::size_t sample_rate,
                                    std::size_t block_size) {
  source_->prepare(sample_rate, block_size);
  silence_.assign(block_size, 0.0F);
  sample_rate_.store(sample_rate, std::memory_order_relaxed);
}

std::span<const float> pausable_audio_source::next_block(
    std::span<const float> hw_in) {
  if (paused_.load(std::memory_order_relaxed)) {
    return {silence_.data(), hw_in.size()};
  }
  const bool playing_file = file_mode_.load(std::memory_order_relaxed);
  const auto block = source_->next_block(hw_in);
  if (playing_file && block.data() != hw_in.data()) {
    playback_frames_.fetch_add(hw_in.size(), std::memory_order_relaxed);
  }
  return block;
}

void pausable_audio_source::start() {
  source_->start();
}

void pausable_audio_source::stop() {
  source_->stop();
}

void pausable_audio_source::load_file(const std::filesystem::path& path) {
  source_->load_file(path);
  set_file_mode(true);
}

void pausable_audio_source::play_file_next(const std::filesystem::path& path) {
  source_->play_file_next(path);
  set_file_mode(true);
}

void pausable_audio_source::play_file_now(const std::filesystem::path& path) {
  source_->play_file_now(path);
  reset_playback_frames();
  set_file_mode(true);
}

void pausable_audio_source::set_file_mode(bool enabled) noexcept {
  file_mode_.store(enabled, std::memory_order_relaxed);
  if (!enabled)
    paused_.store(false, std::memory_order_relaxed);
  source_->set_use_file(enabled);
}

void pausable_audio_source::set_paused(bool paused) noexcept {
  paused_.store(paused, std::memory_order_relaxed);
}

void pausable_audio_source::stop_playback() {
  source_->clear_files();
  file_mode_.store(false, std::memory_order_relaxed);
  paused_.store(false, std::memory_order_relaxed);
  playback_frames_.store(0, std::memory_order_relaxed);
}

void pausable_audio_source::reset_playback_frames() noexcept {
  playback_frames_.store(0, std::memory_order_relaxed);
}

bool pausable_audio_source::file_mode() const noexcept {
  return file_mode_.load(std::memory_order_relaxed);
}

bool pausable_audio_source::paused() const noexcept {
  return paused_.load(std::memory_order_relaxed);
}

std::size_t pausable_audio_source::playback_frames() const noexcept {
  return playback_frames_.load(std::memory_order_relaxed);
}

std::size_t pausable_audio_source::sample_rate() const noexcept {
  return sample_rate_.load(std::memory_order_relaxed);
}

std::string pausable_audio_source::current_file() const {
  return source_->current_file();
}

}  // namespace app
