/* Seguimiento del mínimo, el máximo y el pico a pico de la señal reciente
 * en una ventana deslizante, sin reservar memoria por muestra.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: La histéresis del disparo se ajusta a la excursión de la
 * señal para tolerar ruido con cualquier amplitud (NFR-7, M1-02); la
 * autoescala también necesita el pico a pico reciente (M1-06).
 */

/**
 * @file excursion_tracker.h
 * @brief Minimum, maximum and peak-to-peak of the recent signal.
 */

#ifndef DSP_EXCURSION_TRACKER_H
#define DSP_EXCURSION_TRACKER_H

#include <cstddef>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class excursion_tracker
 * @brief Minimum and maximum of the last few samples of a signal, over a
 *        sliding window, updated sample by sample.
 *
 * @details
 * The window is split into S segments of equal length.  For every
 * segment the tracker keeps only its minimum and maximum, in a ring of S
 * entries, plus the running minimum and maximum of the segment being
 * filled now.  When that segment is full it replaces the oldest entry of
 * the ring.
 *
 * So the extremes reported cover the last S complete segments plus the
 * current partial one: between window() and window() + segment_length()
 * samples.  The window slides in steps of one segment instead of one
 * sample; for its uses (hysteresis and autoscale) that is precise enough,
 * and it costs O(1) per sample and O(S) per query instead of keeping and
 * scanning every sample.
 *
 * reserve() is the only call that allocates.  Non-finite samples are
 * ignored.  Not thread safe.
 */
class excursion_tracker {
 public:
  /// Segments the window is split into when reserve() is not told.
  static constexpr std::size_t DEFAULT_SEGMENTS = 16;

  /**
   * @brief Sizes the window and forgets every sample.
   *
   * @param window_samples  Length of the window, in samples; 0 disables
   *                        the tracker (it then reports 0).
   * @param segments        Number of segments S; 0 is taken as 1.
   * @warning Allocates: call it from prepare(), never per block.
   */
  void reserve(std::size_t window_samples,
               std::size_t segments = DEFAULT_SEGMENTS);

  /// @brief Forgets every sample; keeps the storage.
  void clear() noexcept;

  /**
   * @brief Adds one sample.
   * @param x  The sample; ignored if not finite.
   * @return True if this sample completed a segment, i.e. the reported
   *         extremes just slid by one segment.
   */
  bool push(float x) noexcept;

  /**
   * @brief Adds a block of samples, oldest first.
   * @param samples  The block.
   */
  void push(std::span<const float> samples) noexcept;

  /// @brief Whether at least one finite sample is inside the window.
  [[nodiscard]] bool empty() const noexcept;

  /// @brief Smallest sample in the window; 0 if empty().
  [[nodiscard]] float minimum() const noexcept;

  /// @brief Largest sample in the window; 0 if empty().
  [[nodiscard]] float maximum() const noexcept;

  /// @brief maximum() - minimum(): the peak-to-peak excursion.
  [[nodiscard]] float peak_to_peak() const noexcept {
    return maximum() - minimum();
  }

  /// @brief Samples per segment (0 while disabled).
  [[nodiscard]] std::size_t segment_length() const noexcept {
    return segment_length_;
  }

  /// @brief Length of the window: segments * segment_length().
  [[nodiscard]] std::size_t window() const noexcept {
    return segment_length_ * segment_min_.size();
  }

 private:
  /// Minimum of each complete segment (ring of S entries).
  std::vector<float> segment_min_;
  /// Maximum of each complete segment (same ring).
  std::vector<float> segment_max_;
  /// Samples per segment.
  std::size_t segment_length_ = 0;
  /// Ring slot the next complete segment goes to.
  std::size_t next_slot_ = 0;
  /// Samples counted in the current partial segment (finite or not).
  std::size_t in_current_ = 0;
  /// Running extremes of the current partial segment; +inf and -inf
  /// while it holds no finite sample (see the .cpp).
  float current_min_ = 0.0f;
  float current_max_ = 0.0f;
};

}  // namespace dsp

#endif  // DSP_EXCURSION_TRACKER_H
