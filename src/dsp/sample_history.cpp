/* Historial circular de las últimas muestras de un canal, direccionado con
 * el índice absoluto de cada muestra.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El osciloscopio necesita los últimos 10 s de A y B para armar
 * cuadros alrededor del disparo y explorar la señal detenida (FR-6, FR-7,
 * M1-01); el analizador y el espectrograma reutilizan el mismo historial.
 */

/**
 * @file sample_history.cpp
 * @brief Implementation of the sample history.
 *
 * @details
 * The history is a ring: a fixed array of C = capacity() slots written
 * one after the other, going back to slot 0 after slot C - 1, so the
 * newest samples overwrite the oldest ones.  Nothing is ever moved.
 *
 * Two numbers describe it completely:
 *  - end_: how many samples were pushed, which is also the absolute index
 *    the next sample will get;
 *  - C: how many of them fit.
 * From them, the available samples are [max(0, end_ - C), end_), and
 * sample n is in slot n mod C (n & mask_, since C is a power of two).
 */

#include "dsp/sample_history.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace dsp {

/**
 * @brief Delegates to reserve().
 * @param min_capacity  Minimum number of samples to keep.
 */
sample_history::sample_history(std::size_t min_capacity) {
  reserve(min_capacity);
}

/**
 * @brief Allocates the ring and empties the history.
 *
 * @details
 * Input: the minimum number of samples the caller needs (for the
 * oscilloscope, ceil(10 s * F_s) plus a margin).
 * Effect: the storage gets C = bit_ceil(min_capacity) slots, the smallest
 * power of two not below the request; the indices restart at 0.
 * Restriction: allocates, so it belongs in prepare(), never in the
 * per-block path.
 *
 * @param min_capacity  Minimum number of samples to keep; 0 frees the
 *                      storage.
 */
void sample_history::reserve(std::size_t min_capacity) {
  // Power of two not below the request, e.g. 480000 -> 524288 (2^19).
  // std::bit_ceil(0) is 1, so 0 is handled apart to really free the ring.
  const std::size_t capacity =
      min_capacity == 0 ? 0 : std::bit_ceil(min_capacity);

  // assign() sets the new size and zeroes every slot; shrink_to_fit()
  // returns the memory of a previous, larger ring.
  buffer_.assign(capacity, 0.0f);
  buffer_.shrink_to_fit();

  // With C = 2^k, C - 1 has its k lowest bits set, so n & (C - 1) keeps
  // the k lowest bits of n, which is exactly n mod C.
  mask_ = capacity == 0 ? 0 : capacity - 1;
  end_ = 0;
}

/**
 * @brief Empties the history without touching the storage.
 *
 * @details
 * Only the counter is reset: old values stay in the slots, but they are no
 * longer reachable because begin_index() = end_index() = 0.
 */
void sample_history::clear() noexcept {
  end_ = 0;
}

/**
 * @brief Writes a block of samples after the newest one.
 *
 * @details
 * Input: a block of consecutive samples, oldest first, of any length.
 * Effect: the block is copied into the ring starting at slot end_ mod C,
 * wrapping around the end of the storage if needed; end_ advances by the
 * whole block.
 * Restrictions: no allocation, no locks, no exceptions (noexcept).
 *
 * Design decisions:
 *  - A block longer than C would overwrite its own beginning, so only its
 *    last C samples are copied; end_ still advances by the full length, so
 *    the indices stay equal to the time of the signal.
 *  - The copy is done with at most two memcpy calls (up to the end of the
 *    storage, then from its start) instead of a loop with a modulo per
 *    sample.
 *
 * @param samples  New samples, oldest first.  May be empty.
 */
void sample_history::push(std::span<const float> samples) noexcept {
  const std::size_t capacity = buffer_.size();
  if (capacity == 0 || samples.empty()) {
    // Nothing to store, but the time still advances.
    end_ += static_cast<index_type>(samples.size());
    return;
  }

  // Only the last `capacity` samples of the block can survive: skip the
  // first ones, which would be overwritten by the same block anyway.
  const std::size_t skipped =
      samples.size() > capacity ? samples.size() - capacity : 0;
  const std::span<const float> kept = samples.subspan(skipped);
  // Absolute index of the first sample that is really written.
  const index_type first = end_ + static_cast<index_type>(skipped);

  // Slot where writing starts, and how many samples fit before the end of
  // the storage (head).  The rest (kept.size() - head, maybe 0) goes to
  // the start of the storage.
  const std::size_t start = static_cast<std::size_t>(first) & mask_;
  const std::size_t head = std::min(kept.size(), capacity - start);
  std::memcpy(buffer_.data() + start, kept.data(), head * sizeof(float));
  std::memcpy(buffer_.data(), kept.data() + head,
              (kept.size() - head) * sizeof(float));

  end_ += static_cast<index_type>(samples.size());
}

/**
 * @brief Number of samples available.
 *
 * @details
 * Before the ring fills up every pushed sample is available (end_ of
 * them); afterwards, only the last C.
 *
 * @return min(end_index(), capacity()).
 */
std::size_t sample_history::size() const noexcept {
  const auto pushed = static_cast<std::size_t>(end_);
  return std::min(pushed, buffer_.size());
}

/**
 * @brief Checks whether a range of indices can still be read.
 *
 * @details
 * The range [first, first + count) is available when it starts at or
 * after the oldest sample still stored (begin_index()) and ends at or
 * before the newest one (end_index()).  Checking first <= end_ before the
 * subtraction keeps end_ - first non-negative, so its conversion to
 * size_t cannot wrap into a huge number.
 *
 * @param first  Index of the first sample of the range.
 * @param count  Number of samples of the range.
 * @return True if the whole range is available.
 */
bool sample_history::contains(index_type first,
                              std::size_t count) const noexcept {
  if (first < begin_index() || first > end_) {
    return false;
  }
  // end_ - first samples exist from `first` up to the newest one.
  return static_cast<std::size_t>(end_ - first) >= count;
}

/**
 * @brief Gives read access to a range without copying it.
 *
 * @details
 * Input: an available range [first, first + count).
 * Output: the range as two spans into the storage.  The first starts at
 * slot first mod C and runs up to the end of the storage or the end of
 * the range; the second, if the range wraps, takes the rest from slot 0.
 *
 * Example with C = 16, first = 26, count = 12: the first piece is slots
 * 10..15 (indices 26..31) and the second slots 0..5 (indices 32..37).
 *
 * @param first  Index of the first sample of the range.
 * @param count  Number of samples of the range.
 * @return The two pieces, or empty segments if the range is empty or not
 *         available.
 */
sample_history::segments sample_history::view(
    index_type first, std::size_t count) const noexcept {
  if (count == 0 || !contains(first, count)) {
    return {};
  }
  const std::size_t start = static_cast<std::size_t>(first) & mask_;
  // Samples of the range that fit before the end of the storage.
  const std::size_t head = std::min(count, buffer_.size() - start);
  return {std::span<const float>(buffer_.data() + start, head),
          std::span<const float>(buffer_.data(), count - head)};
}

/**
 * @brief Copies a range into a caller's buffer.
 *
 * @details
 * Uses view() and copies its two pieces one after the other, so the
 * destination receives the samples in order.  Checking the range first
 * guarantees that a failed call leaves @p out exactly as it was.
 *
 * @param first  Index of the first sample to copy.
 * @param out    Destination; its size decides how many samples are copied.
 * @return True if the range was available and copied.
 */
bool sample_history::copy(index_type first,
                          std::span<float> out) const noexcept {
  if (!contains(first, out.size())) {
    return false;
  }
  const segments parts = view(first, out.size());
  // Older piece first, then the newer one right after it.
  std::copy(parts.first.begin(), parts.first.end(), out.begin());
  std::copy(parts.second.begin(), parts.second.end(),
            out.begin() + static_cast<std::ptrdiff_t>(parts.first.size()));
  return true;
}

}  // namespace dsp
