/* Cola SPSC sin pérdidas de cuadros {A, B} entre el hilo de audio y el hilo
 * de los instrumentos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: dsp::spsc_sample_queue acepta pushes parciales y no informa el
 * espacio libre, lo que desalinearía A y B; esta cola acepta o rechaza el
 * bloque completo de ambos canales (NFR-2).
 */

/**
 * @file frame_queue.cpp
 * @brief Implementation of the {A, B} frame queue.
 */

#include "acquisition/frame_queue.h"

#include <algorithm>
#include <cstring>

namespace acquisition {

namespace {

/// Copies @p src into the ring @p ring starting at slot @p start, wrapping
/// around its end.
void copy_into_ring(std::span<const float> src, std::vector<float>& ring,
                    std::size_t start) noexcept {
  const std::size_t first = std::min(src.size(), ring.size() - start);
  std::memcpy(ring.data() + start, src.data(), first * sizeof(float));
  std::memcpy(ring.data(), src.data() + first,
              (src.size() - first) * sizeof(float));
}

/// Copies @p dest.size() samples of the ring @p ring, starting at slot
/// @p start, into @p dest, wrapping around the end of the ring.
void copy_from_ring(const std::vector<float>& ring, std::size_t start,
                    std::span<float> dest) noexcept {
  const std::size_t first = std::min(dest.size(), ring.size() - start);
  std::memcpy(dest.data(), ring.data() + start, first * sizeof(float));
  std::memcpy(dest.data() + first, ring.data(),
              (dest.size() - first) * sizeof(float));
}

}  // namespace

frame_queue::frame_queue(std::size_t capacity_frames) {
  reserve(capacity_frames);
}

void frame_queue::reserve(std::size_t capacity_frames) {
  slots_ = capacity_frames + 1;
  a_.assign(slots_, 0.0f);
  b_.assign(slots_, 0.0f);
  read_.store(0, std::memory_order_relaxed);
  write_.store(0, std::memory_order_relaxed);
  dropped_.store(0, std::memory_order_relaxed);
}

bool frame_queue::push(std::span<const float> a,
                       std::span<const float> b) noexcept {
  const std::size_t frames = a.size();
  if (frames != b.size() || slots_ == 0) {
    dropped_.fetch_add(std::max(a.size(), b.size()), std::memory_order_relaxed);
    return false;
  }
  if (frames == 0) {
    return true;
  }

  const std::size_t write = write_.load(std::memory_order_relaxed);
  const std::size_t read = read_.load(std::memory_order_acquire);
  const std::size_t free = (read + slots_ - write - 1) % slots_;
  if (frames > free) {
    // All or nothing: a partial block would shift B against A forever.
    dropped_.fetch_add(frames, std::memory_order_relaxed);
    return false;
  }

  copy_into_ring(a, a_, write);
  copy_into_ring(b, b_, write);
  write_.store((write + frames) % slots_, std::memory_order_release);
  return true;
}

std::size_t frame_queue::pop(std::span<float> a, std::span<float> b) noexcept {
  if (slots_ == 0) {
    return 0;
  }
  const std::size_t read = read_.load(std::memory_order_relaxed);
  const std::size_t write = write_.load(std::memory_order_acquire);
  const std::size_t used = (write + slots_ - read) % slots_;
  const std::size_t frames = std::min({used, a.size(), b.size()});
  if (frames == 0) {
    return 0;
  }

  copy_from_ring(a_, read, a.first(frames));
  copy_from_ring(b_, read, b.first(frames));
  read_.store((read + frames) % slots_, std::memory_order_release);
  return frames;
}

std::size_t frame_queue::size() const noexcept {
  if (slots_ == 0) {
    return 0;
  }
  const std::size_t read = read_.load(std::memory_order_acquire);
  const std::size_t write = write_.load(std::memory_order_acquire);
  return (write + slots_ - read) % slots_;
}

}  // namespace acquisition