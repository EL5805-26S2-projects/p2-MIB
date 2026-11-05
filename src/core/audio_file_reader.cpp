/**
 * @file audio_file_reader.cpp
 * @brief Implementation of asynchronous audio file reader and resampler.
 * @version v0.5.0
 *
 * Copyright (C) 2023-2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the authors nor the names of its contributors may be
 *    used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include "core/audio_file_reader.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <span>

namespace dsp {

audio_file_reader::audio_file_reader() = default;

audio_file_reader::~audio_file_reader() {
  stop();
}

void audio_file_reader::init(std::size_t block_size, std::size_t sampling_rate,
                             std::size_t buffer_blocks) {
  // Reallocation permitted only when not actively decoding
  if (!playing_file_.load(std::memory_order_relaxed)) {
    block_size_ = block_size;
    sample_rate_ = sampling_rate;
    ring_buffer_.allocate(buffer_blocks, file_block(block_size_));
  }
}

void audio_file_reader::start() {
  if (!running_.load()) {
    running_.store(true);
    worker_thread_ = std::thread(&audio_file_reader::worker_loop, this);
  }
}

void audio_file_reader::stop() {
  running_.store(false);
  if (worker_thread_.joinable()) {
    worker_thread_.join();
  }
  // The worker is joined, so this thread is now the only one that can
  // touch libsndfile.  Close directly rather than via the abort flag,
  // because there is no longer a worker left to consume that flag.
  {
    std::lock_guard<std::mutex> lock(playlist_mutex_);
    playlist_.clear();
  }
  close_current_file();
}

bool audio_file_reader::append_file(const std::filesystem::path& file) {
  if (std::filesystem::exists(file)) {
    std::lock_guard<std::mutex> lock(playlist_mutex_);
    playlist_.push_back(file);
    return true;
  }
  return false;
}

bool audio_file_reader::insert_file_next(const std::filesystem::path& file) {
  if (!std::filesystem::exists(file)) {
    return false;
  }
  std::lock_guard<std::mutex> lock(playlist_mutex_);
  playlist_.push_front(file);
  return true;
}

bool audio_file_reader::play_file_now(const std::filesystem::path& file) {
  // Queue first, abort second: the worker closes the current decoder and
  // then immediately finds this file at the front of the playlist.  Doing
  // it in the opposite order would leave a window in which the worker
  // finds an empty playlist and goes idle.
  if (!insert_file_next(file)) {
    return false;
  }
  abort_requested_.store(true, std::memory_order_release);
  return true;
}

void audio_file_reader::clear_playlist() {
  {
    std::lock_guard<std::mutex> lock(playlist_mutex_);
    playlist_.clear();
  }
  if (running_.load(std::memory_order_relaxed)) {
    // Hand the close over to the worker thread; see abort_requested_.
    // Closing the SNDFILE* here would race with sf_readf_float().
    abort_requested_.store(true, std::memory_order_release);
  } else {
    // No worker running: safe to close on this thread.
    close_current_file();
  }
}

bool audio_file_reader::busy() const {
  std::lock_guard<std::mutex> lock(playlist_mutex_);
  return !playlist_.empty() || opening_ ||
         playing_file_.load(std::memory_order_relaxed) ||
         ready_blocks_.load(std::memory_order_acquire) > 0;
}

std::string audio_file_reader::current_file() const {
  std::lock_guard<std::mutex> lock(playlist_mutex_);
  return current_file_;
}

void audio_file_reader::close_current_file() {
  if (file_handler_ != nullptr) {
    sf_close(file_handler_);
    file_handler_ = nullptr;
  }
  playing_file_.store(false, std::memory_order_relaxed);
  std::lock_guard<std::mutex> lock(playlist_mutex_);
  current_file_.clear();
}

void audio_file_reader::discard_pending_blocks() {
  // Drop every decoded-but-unplayed block so an aborted file does not keep
  // sounding.  With the default 10 blocks this is ~50-200 ms of audio
  // depending on the period size, which is far too much to let drain.
  for (std::size_t i = 0; i < ring_buffer_.size(); ++i) {
    Status expected = Status::ReadyToPlay;
    // Compare-exchange, not a plain store: a block the audio thread has
    // already claimed (Playing) must be left alone so it can be released
    // normally.  At most one block of the abandoned file is still heard.
    if (ring_buffer_[i].status.compare_exchange_strong(
            expected, Status::Garbage, std::memory_order_acq_rel,
            std::memory_order_relaxed)) {
      ready_blocks_.fetch_sub(1, std::memory_order_acq_rel);
    }
  }
}

audio_file_reader::file_block* audio_file_reader::next_block() {
  // Wait-free linear scan over the preallocated ring buffer
  for (std::size_t i = 0; i < ring_buffer_.size(); ++i) {
    auto& block = ring_buffer_[i];
    // Atomically claim the slot.  A plain load-then-store would let an
    // abort mark the block Garbage in between the two operations, so the
    // worker and the audio thread would both believe they own it.
    Status expected = Status::ReadyToPlay;
    if (block.status.compare_exchange_strong(expected, Status::Playing,
                                             std::memory_order_acquire,
                                             std::memory_order_relaxed)) {
      ready_blocks_.fetch_sub(1, std::memory_order_acq_rel);
      return &block;
    }
  }
  return nullptr;
}

void audio_file_reader::worker_loop() {
  // Compute period duration in microseconds for half-period polling sleep
  const double period_us = 1e6 * static_cast<double>(block_size_) /
                           static_cast<double>(sample_rate_);
  const auto sleep_dur =
      std::chrono::duration<double, std::micro>(period_us / 2.0);

  while (running_.load(std::memory_order_relaxed)) {
    // Consume any pending abort before touching the playlist.  This is
    // the ONLY place the current decoder is closed while streaming, which
    // is what keeps every libsndfile call on this single thread.
    //
    // Latency: an abort is noticed within one polling period (half a
    // block), i.e. a few milliseconds.  That is the cost of using a flag
    // rather than a condition variable, and it is imperceptible.
    if (abort_requested_.exchange(false, std::memory_order_acquire)) {
      close_current_file();
      discard_pending_blocks();
    }
    check_files();
    read_buffers();
    std::this_thread::sleep_for(sleep_dur);
  }
}

void audio_file_reader::check_files() {
  while (!playing_file_.load(std::memory_order_relaxed)) {
    std::unique_lock<std::mutex> lock(playlist_mutex_);
    if (playlist_.empty()) {
      return;
    }
    auto file = playlist_.front();
    playlist_.pop_front();
    opening_ = true;
    lock.unlock();

    SF_INFO info{};
    file_handler_ = sf_open(file.string().c_str(), SFM_READ, &info);
    if (file_handler_ == nullptr) {
      // Unreadable file: report and move on to the next playlist entry.
      // append_file() already rejects paths that do not exist, so this
      // catches unsupported formats and permission errors.
      std::cerr << "E> audio_file_reader: Cannot open " << file << "\n";
      {
        std::lock_guard<std::mutex> failed_lock(playlist_mutex_);
        opening_ = false;
      }
      continue;
    }

    current_file_sample_rate_ = static_cast<std::size_t>(info.samplerate);
    current_file_channels_ = static_cast<std::size_t>(info.channels);

    // Publish the path so the GUI can display what is playing.  This
    // re-locks because the playlist lock was released above, before the
    // potentially slow sf_open() call.
    {
      std::lock_guard<std::mutex> name_lock(playlist_mutex_);
      current_file_ = file.string();
    }

    // Preallocate intermediate file cache sized to read native blocks
    cache_size_ = (block_size_ * current_file_sample_rate_ + sample_rate_ - 1) /
                  sample_rate_;
    file_cache_.resize(current_file_channels_ * cache_size_);
    mono_cache_.resize(cache_size_);
    resampler_.configure(current_file_sample_rate_, sample_rate_, cache_size_);

    playing_file_.store(true, std::memory_order_relaxed);
    {
      std::lock_guard<std::mutex> opened_lock(playlist_mutex_);
      opening_ = false;
    }
  }
}

void audio_file_reader::read_buffers() {
  if (!playing_file_.load(std::memory_order_relaxed)) {
    return;
  }

  // Advance head past blocks that have already been consumed by audio thread
  while (!ring_buffer_.empty() &&
         ring_buffer_.front().status.load(std::memory_order_acquire) ==
             Status::Garbage) {
    ring_buffer_.pop_front();
  }

  // Populate available slots in the ring buffer up to capacity
  while (playing_file_.load(std::memory_order_relaxed) &&
         !ring_buffer_.full()) {
    ring_buffer_.push_back();
    read_block(ring_buffer_.back());
  }
}

void audio_file_reader::read_block(file_block& block) {
  if (file_handler_ == nullptr &&
      !playing_file_.load(std::memory_order_relaxed)) {
    ready_blocks_.fetch_add(1, std::memory_order_acq_rel);
    block.status.store(Status::ReadyToPlay, std::memory_order_release);
    return;
  }

  // DESIGN LORE: The resampler keeps the exact read position across
  // blocks, so a file lasts exactly as long at the system rate as at its
  // own; with equal rates it copies the samples bit for bit.  The reader
  // only feeds it downmixed native frames until a block is full.
  std::size_t out_idx = 0;
  while (out_idx < block_size_ && !resampler_.exhausted()) {
    out_idx += resampler_.pull(std::span<float>(
        block.float_data.data() + out_idx, block_size_ - out_idx));
    if (out_idx == block_size_ || resampler_.exhausted()) {
      break;
    }
    if (file_handler_ == nullptr) {
      resampler_.finish();  // drain what the kernel still holds
      continue;
    }

    // Read interleaved frames from audio file into temporary cache
    const std::size_t wanted = std::min(cache_size_, resampler_.free_input());
    if (wanted == 0) {
      break;  // cannot happen with the sizes from check_files(); no hang
    }
    const sf_count_t read_frames = sf_readf_float(
        file_handler_, file_cache_.data(), static_cast<sf_count_t>(wanted));
    const auto frames =
        static_cast<std::size_t>(std::max<sf_count_t>(read_frames, 0));

    // Downmix multi-channel audio to mono
    for (std::size_t f = 0; f < frames; ++f) {
      float acc = 0.0f;
      for (std::size_t ch = 0; ch < current_file_channels_; ++ch) {
        acc += file_cache_[f * current_file_channels_ + ch];
      }
      mono_cache_[f] = acc / static_cast<float>(current_file_channels_);
    }
    (void)resampler_.push(std::span<const float>(mono_cache_.data(), frames));

    // Handle end-of-file condition
    if (frames < wanted) {
      // End of track: close the decoder here (worker thread).
      sf_close(file_handler_);
      file_handler_ = nullptr;
      resampler_.finish();
    }
  }

  if (resampler_.exhausted()) {
    // Every sample of the track has been delivered.  NOTE: current_file_
    // is deliberately NOT cleared here.  When the playlist runs dry the
    // GUI keeps showing the last file played, so the user can press Enter
    // to hear it again.  check_files() will overwrite it as soon as
    // another track starts.
    playing_file_.store(false, std::memory_order_relaxed);
  }

  for (std::size_t n = 0; n < out_idx; ++n) {
    block.q15_data[n] = fixed_point::to_q15(block.float_data[n]);
  }
  // Zero-fill remaining samples if track ended mid-block
  for (; out_idx < block_size_; ++out_idx) {
    block.float_data[out_idx] = 0.0f;
    block.q15_data[out_idx] = 0;
  }

  // Release ordering: publishes the float_data / q15_data writes above to
  // the audio thread's acquiring compare-exchange in next_block().
  ready_blocks_.fetch_add(1, std::memory_order_acq_rel);
  block.status.store(Status::ReadyToPlay, std::memory_order_release);
}

}  // namespace dsp
