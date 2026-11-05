/**
 * @file audio_backend.h
 * @brief Abstract interface decoupling hardware audio backends (JACK, ALSA).
 * @version v0.2.0
 *
 * Copyright (C) 2023-2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#ifndef AUDIO_BACKEND_H
#define AUDIO_BACKEND_H

#include <atomic>
#include <cstddef>
#include <functional>
#include <iostream>
#include <span>
#include <string_view>

#include "core/audio_types.h"

namespace dsp {

class audio_backend {
 public:
  using float_callback =
      std::function<void(std::span<const float> in, std::span<float> out)>;
  using q15_callback =
      std::function<void(std::span<const q15_t> in, std::span<q15_t> out)>;

  virtual ~audio_backend() = default;

  virtual bool initialize(std::string_view client_name, float_callback cb) = 0;
  virtual bool initialize(std::string_view client_name, q15_callback cb) = 0;

  virtual bool start() = 0;
  virtual void stop() = 0;

  [[nodiscard]] virtual std::size_t sample_rate() const noexcept = 0;
  [[nodiscard]] virtual std::size_t buffer_size() const noexcept = 0;

  /**
   * @brief Whether the backend is still able to deliver audio.
   *
   * True from a successful initialize() until the backend hits a
   * condition it does not support recovering from (the audio server
   * shut down; the audio server changed the negotiated block size at
   * runtime). Once false, the backend guarantees it has stopped
   * touching any buffer sized from sample_rate()/buffer_size() and
   * will not call its float_callback/q15_callback again — the caller
   * is expected to notice (poll this from a non-real-time thread) and
   * unwind via stop(), the same way it would at normal exit.
   *
   * @note ALSA's period size cannot change without reopening the
   * device, so alsa_backend goes false only on an error it cannot
   * recover from (a device that disappeared).
   */
  [[nodiscard]] bool is_alive() const noexcept {
    return alive_.load(std::memory_order_acquire);
  }

  /// @brief Whether xruns() counts anything (PipeWire does not).
  [[nodiscard]] virtual bool counts_xruns() const noexcept {
    return false;
  }

  /**
   * @brief Blocks lost since initialize() because the processing did not
   *        keep up with the device or server (xruns).
   *
   * DESIGN LORE: The requirement of the homework on the cost of the
   * filter is "no xruns", so the program reports them instead of letting
   * them pass as clicks nobody can attribute.
   */
  [[nodiscard]] std::size_t xruns() const noexcept {
    return xruns_.load(std::memory_order_relaxed);
  }

 protected:
  /**
   * @brief Marks the backend fatally broken and logs why, once.
   *
   * Call this — and only this, never anything that allocates or takes
   * a lock the GUI thread might hold — from inside a real-time
   * callback the moment it detects a condition this codebase cannot
   * recover from. Safe to call from the real-time thread: it touches
   * only an atomic flag, and std::cerr's own internal lock is not one
   * any other thread in this program holds while blocked.
   *
   * compare_exchange ensures the message is printed once even if
   * multiple callbacks (e.g. PipeWire's capture and playback streams)
   * detect the same problem in the same audio period.
   *
   * @param what One-line, human-readable description of the failure.
   */
  /// @brief Adds @p n lost blocks to xruns().  Real-time safe.
  void add_xruns(std::size_t n) noexcept {
    xruns_.fetch_add(n, std::memory_order_relaxed);
  }

  void mark_fatal_error(std::string_view what) noexcept {
    bool expected = true;
    if (alive_.compare_exchange_strong(expected, false,
                                       std::memory_order_acq_rel)) {
      std::cerr << "E> " << what << "\n";
    }
  }

 private:
  std::atomic<bool> alive_{true};
  std::atomic<std::size_t> xruns_{0};
};

}  // namespace dsp

#endif  // AUDIO_BACKEND_H
