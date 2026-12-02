/* Búfer triple sin bloqueo: un hilo escribe el valor más reciente y otro lo
 * lee, sin mutex y sin que ninguno espere al otro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Pasar cuadros del hilo de los instrumentos a la GUI y
 * configuración de la GUI a los instrumentos sin bloquear ninguno de los
 * dos hilos (M1-07); el analizador, el espectrograma y M5-02 lo
 * reutilizan.
 */

/**
 * @file triple_buffer.h
 * @brief Lock-free single-writer single-reader "latest value" exchange.
 */

#ifndef APP_TRIPLE_BUFFER_H
#define APP_TRIPLE_BUFFER_H

#include <array>
#include <atomic>
#include <cstdint>

namespace app {

/**
 * @class triple_buffer
 * @brief Hands the newest value of type T from one writer thread to one
 *        reader thread, using three copies and one atomic index.
 *
 * @details
 * The three slots have three roles, which rotate:
 *  - @b back: the slot the writer fills (only the writer touches it);
 *  - @b front: the slot the reader looks at (only the reader touches it);
 *  - @b middle: the slot in between, owned by nobody.
 *
 * Writing: the writer fills its back slot and calls publish(), which swaps
 * back and middle in one atomic exchange and marks the middle as "new".
 * Reading: update() swaps front and middle in one atomic exchange if the
 * middle is new.  Each side only ever touches its own slot, and the swap
 * hands a slot over completely, so no slot is ever used by both threads
 * at once: no mutex is needed and neither thread ever waits.
 *
 * @verbatim
 *   writer:  fill back ---- publish(): back <-> middle (mark new)
 *   reader:                  update(): front <-> middle (if new) -- read front
 * @endverbatim
 *
 * The reader always gets the newest value published; values published in
 * between two update() calls are skipped, which is what a display wants
 * (the screen only needs the latest frame).
 *
 * @par Memory ordering
 * The shared state is one byte, middle_: bits 0-1 hold the index of the
 * middle slot and bit 2 the "new" flag.  Both swaps use
 * std::memory_order_acq_rel: the release half makes everything the writer
 * wrote into the slot visible before the index that hands it over, and
 * the acquire half makes the reader see that data once it takes the
 * index.  The same holds in the other direction for the slot the reader
 * gives back.
 *
 * @par Allocation
 * The slots are full T objects created in the constructor.  Copying a
 * value into a slot (write()) reuses the slot's memory: for a T with
 * vectors, assignment only allocates when a vector grows beyond what that
 * slot held before, so after the first few frames nothing is allocated.
 *
 * @tparam T  Copy-assignable value type.
 */
template <typename T>
class triple_buffer {
 public:
  /// @brief Three default-constructed slots; nothing published yet.
  triple_buffer() = default;

  /// @brief Three copies of @p initial; nothing published yet.
  explicit triple_buffer(const T& initial)
      : slots_{initial, initial, initial} {}

  triple_buffer(const triple_buffer&) = delete;
  triple_buffer& operator=(const triple_buffer&) = delete;

  // ----- Writer side (one thread only) -----

  /**
   * @brief The slot the writer fills before publish().
   * @return The back slot; it may hold an older value.
   */
  [[nodiscard]] T& write_buffer() noexcept {
    return slots_[back_];
  }

  /**
   * @brief Makes the back slot the newest value for the reader.
   *
   * @details
   * One atomic exchange puts the back slot in the middle, marked new, and
   * gives the writer the old middle slot as its next back slot.
   */
  void publish() noexcept {
    const std::uint8_t old = middle_.exchange(
        static_cast<std::uint8_t>(back_ | NEW_FLAG), std::memory_order_acq_rel);
    back_ = static_cast<std::uint8_t>(old & INDEX_MASK);
  }

  /**
   * @brief Copies @p value into the back slot and publishes it.
   * @param value  The new value.
   */
  void write(const T& value) {
    write_buffer() = value;
    publish();
  }

  // ----- Reader side (one thread only) -----

  /**
   * @brief Takes the newest published value, if there is one.
   *
   * @details
   * A relaxed load first checks the flag, so that the common case (nothing
   * new) does not write to the shared byte.  If it is set, one atomic
   * exchange gives the front slot back as the middle (not new) and takes
   * the published one as the front.
   *
   * @return True if read_buffer() now holds a value it did not hold before.
   */
  bool update() noexcept {
    if ((middle_.load(std::memory_order_relaxed) & NEW_FLAG) == 0) {
      return false;
    }
    const std::uint8_t old =
        middle_.exchange(front_, std::memory_order_acq_rel);
    front_ = static_cast<std::uint8_t>(old & INDEX_MASK);
    return true;
  }

  /**
   * @brief The value the reader holds: the newest one taken by update().
   * @return The front slot (a default or initial value before any update).
   */
  [[nodiscard]] const T& read_buffer() const noexcept {
    return slots_[front_];
  }

  /// @brief Whether a value was published since the reader's last update().
  [[nodiscard]] bool has_new() const noexcept {
    return (middle_.load(std::memory_order_relaxed) & NEW_FLAG) != 0;
  }

 private:
  /// Bits of middle_ holding the slot index (0, 1 or 2).
  static constexpr std::uint8_t INDEX_MASK = 0x3;
  /// Bit of middle_ telling that the middle slot was published and not read.
  static constexpr std::uint8_t NEW_FLAG = 0x4;

  static_assert(std::atomic<std::uint8_t>::is_always_lock_free,
                "triple_buffer needs a lock-free atomic byte");

  std::array<T, 3> slots_{};
  /// Writer's slot; touched only by the writer.
  std::uint8_t back_ = 0;
  /// Reader's slot; touched only by the reader.
  std::uint8_t front_ = 1;
  /// Middle slot index plus the new flag; shared, atomic.
  std::atomic<std::uint8_t> middle_{2};
};

}  // namespace app

#endif  // APP_TRIPLE_BUFFER_H
