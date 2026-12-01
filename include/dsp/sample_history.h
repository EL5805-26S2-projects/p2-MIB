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
 * @file sample_history.h
 * @brief Ring buffer of the most recent samples of one channel.
 */

#ifndef DSP_SAMPLE_HISTORY_H
#define DSP_SAMPLE_HISTORY_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class sample_history
 * @brief Keeps the last capacity() samples of one channel and lets any of
 *        them be read by its absolute index.
 *
 * @details
 * Every sample pushed since the last reserve() or clear() gets an absolute
 * index: the first one is 0, the next 1, and so on.  Sample n was taken at
 * t = n / F_s, so the index is also the time axis of the instruments.
 * Indices never wrap; only the storage does.  The samples still available
 * are those with index in [begin_index(), end_index()).
 *
 * @par Example (capacity 16)
 * After pushing 40 samples, end_index() is 40 and samples 0..23 were
 * overwritten, so begin_index() is 24.  Sample 26 lives in slot
 * 26 mod 16 = 10 of the storage.
 *
 * @par Real-time behaviour
 * reserve() is the only call that allocates.  push(), at(), view() and
 * copy() do not allocate, lock or throw, so the history can be fed on
 * every block by the instrument thread.
 *
 * @par Thread safety
 * None: one thread at a time, like the instruments that own it.
 *
 * DESIGN LORE: The capacity is rounded up to a power of two C, so the slot
 * of index n is n & (C - 1) instead of n % C: a bit mask instead of a
 * division in at(), which the interpolators call once per kernel tap.  The
 * extra room only makes the history longer than requested, never shorter.
 */
class sample_history {
 public:
  /// Absolute index of a sample since reserve() or clear().  Signed, so
  /// that arithmetic like "trigger index - 300" never wraps around.
  using index_type = std::int64_t;

  /**
   * @struct segments
   * @brief A range of samples as two consecutive pieces of storage.
   *
   * A range that crosses the end of the storage continues at its start, so
   * it is returned in two pieces: @c first (up to the end of the storage)
   * and @c second (from the start).  @c second is empty when the range
   * does not wrap.  Reading @c first and then @c second gives the samples
   * in order.
   */
  struct segments {
    std::span<const float> first;   ///< Older piece of the range.
    std::span<const float> second;  ///< Newer piece; may be empty.

    /// @brief Total number of samples in both pieces.
    [[nodiscard]] std::size_t size() const noexcept {
      return first.size() + second.size();
    }
  };

  /// @brief An empty history with no storage; call reserve() before use.
  sample_history() = default;

  /**
   * @brief Creates a history with room for at least @p min_capacity
   *        samples.
   * @param min_capacity  Minimum number of samples to keep.
   * @throws std::bad_alloc if the storage cannot be allocated.
   */
  explicit sample_history(std::size_t min_capacity);

  /**
   * @brief Allocates room for at least @p min_capacity samples and empties
   *        the history.
   *
   * The capacity becomes the smallest power of two not below
   * @p min_capacity; 0 frees the storage.  Indices restart at 0.
   *
   * @param min_capacity  Minimum number of samples to keep.
   * @warning Allocates: call it from prepare(), never per block.
   * @throws std::bad_alloc if the storage cannot be allocated.
   */
  void reserve(std::size_t min_capacity);

  /**
   * @brief Forgets every sample and restarts the indices at 0.
   *
   * Keeps the storage, so it is cheap and does not allocate.
   */
  void clear() noexcept;

  /**
   * @brief Appends @p samples after the newest one.
   *
   * If more than capacity() samples arrive at once only the last
   * capacity() are stored, but end_index() still advances by all of them,
   * so the indices keep matching the time of the signal.  With capacity 0
   * only end_index() advances.
   *
   * @param samples  New samples, oldest first.  May be empty.
   */
  void push(std::span<const float> samples) noexcept;

  /// @brief Number of samples the history can hold (a power of two, or 0).
  [[nodiscard]] std::size_t capacity() const noexcept {
    return buffer_.size();
  }

  /// @brief Number of samples available now: min(end_index(), capacity()).
  [[nodiscard]] std::size_t size() const noexcept;

  /// @brief Index the next pushed sample will get; equals the number of
  ///        samples pushed since reserve() or clear().
  [[nodiscard]] index_type end_index() const noexcept {
    return end_;
  }

  /// @brief Index of the oldest sample still available.
  [[nodiscard]] index_type begin_index() const noexcept {
    return end_ - static_cast<index_type>(size());
  }

  /**
   * @brief Whether all samples with index in [first, first + count) are
   *        available.
   *
   * @param first  Index of the first sample of the range.
   * @param count  Number of samples of the range.
   * @return True if the whole range is inside [begin_index(), end_index()).
   *         An empty range (@p count = 0) is available when @p first lies
   *         inside [begin_index(), end_index()].
   */
  [[nodiscard]] bool contains(index_type first,
                              std::size_t count) const noexcept;

  /**
   * @brief Sample with absolute index @p index.
   *
   * @param index  Absolute index of the sample.
   * @return The stored sample.
   * @pre contains(index, 1).  Not checked, for speed: an index outside the
   *      history returns some other stored sample.  Callers check the
   *      whole range once with contains() and then read it with at().
   */
  [[nodiscard]] float at(index_type index) const noexcept {
    // Slot of the sample: index mod capacity, computed with the mask
    // because the capacity is a power of two.
    return buffer_[static_cast<std::size_t>(index) & mask_];
  }

  /**
   * @brief The samples with index in [first, first + count), without
   *        copying them.
   *
   * @param first  Index of the first sample of the range.
   * @param count  Number of samples of the range.
   * @return The range as two pieces (see segments); empty segments if
   *         the range is empty or not available.
   * @note The spans point into the history: a later push() may overwrite
   *       what they show.
   */
  [[nodiscard]] segments view(index_type first,
                              std::size_t count) const noexcept;

  /**
   * @brief Copies the samples with index in [first, first + out.size())
   *        into @p out.
   *
   * @param first  Index of the first sample to copy.
   * @param out    Destination; its size is the number of samples copied.
   * @return True if the range was available and copied; false, with
   *         @p out untouched, otherwise.
   */
  bool copy(index_type first, std::span<float> out) const noexcept;

 private:
  /// Storage of the ring; its size is the capacity.
  std::vector<float> buffer_;
  /// capacity() - 1, so that index & mask_ is the slot of an index; 0
  /// while there is no storage.
  std::size_t mask_ = 0;
  /// Index of the next sample to push (= samples pushed so far).
  index_type end_ = 0;
};

}  // namespace dsp

#endif  // DSP_SAMPLE_HISTORY_H
