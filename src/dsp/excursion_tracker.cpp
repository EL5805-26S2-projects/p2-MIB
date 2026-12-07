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
 * @file excursion_tracker.cpp
 * @brief Implementation of the excursion tracker.
 *
 * @details
 * Empty extremes are represented with infinities: a segment without
 * finite samples has minimum +inf and maximum -inf.  With that
 * convention, "min of several segments" is just std::min over all of
 * them (an empty segment never wins), and the window is empty exactly
 * when the combined maximum is still below the combined minimum.
 */

#include "dsp/excursion_tracker.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace dsp {

namespace {

/// Minimum of a segment with no finite sample yet.
constexpr float EMPTY_MIN = std::numeric_limits<float>::infinity();
/// Maximum of a segment with no finite sample yet.
constexpr float EMPTY_MAX = -std::numeric_limits<float>::infinity();

}  // namespace

/**
 * @brief Allocates the ring of segment extremes and empties the tracker.
 *
 * @details
 * The segment length is ceil(window_samples / segments), so the S
 * segments together cover at least the requested window.  Example: a
 * 100 ms window at 48 kHz is 4800 samples; with S = 16 each segment has
 * 300 samples.
 *
 * @param window_samples  Length of the window; 0 disables the tracker.
 * @param segments        Number of segments S (0 is taken as 1).
 */
void excursion_tracker::reserve(std::size_t window_samples,
                                std::size_t segments) {
  segments = std::max<std::size_t>(segments, 1);
  if (window_samples == 0) {
    segment_min_.clear();
    segment_max_.clear();
    segment_length_ = 0;
  } else {
    // Integer ceiling of window_samples / segments.
    segment_length_ = (window_samples + segments - 1) / segments;
    segment_min_.assign(segments, EMPTY_MIN);
    segment_max_.assign(segments, EMPTY_MAX);
  }
  clear();
}

/**
 * @brief Forgets every sample without freeing the ring.
 */
void excursion_tracker::clear() noexcept {
  std::fill(segment_min_.begin(), segment_min_.end(), EMPTY_MIN);
  std::fill(segment_max_.begin(), segment_max_.end(), EMPTY_MAX);
  next_slot_ = 0;
  in_current_ = 0;
  current_min_ = EMPTY_MIN;
  current_max_ = EMPTY_MAX;
}

/**
 * @brief Adds one sample to the current segment.
 *
 * @details
 * Effect: the running extremes of the current segment take the sample
 * into account; when the segment reaches segment_length() samples, its
 * extremes are written over the oldest slot of the ring and a new,
 * empty segment starts.  O(1), no allocation.
 *
 * Every sample counts towards the segment length, finite or not, so the
 * segments stay aligned with time even if some samples are NaN; only the
 * finite ones affect the extremes.
 *
 * @param x  The sample.
 * @return True if the sample closed a segment.
 */
bool excursion_tracker::push(float x) noexcept {
  if (segment_length_ == 0) {
    return false;  // disabled
  }
  if (std::isfinite(x)) {
    current_min_ = std::min(current_min_, x);
    current_max_ = std::max(current_max_, x);
  }
  if (++in_current_ < segment_length_) {
    return false;
  }
  // The current segment is complete: store it over the oldest one.
  segment_min_[next_slot_] = current_min_;
  segment_max_[next_slot_] = current_max_;
  next_slot_ = (next_slot_ + 1) % segment_min_.size();
  in_current_ = 0;
  current_min_ = EMPTY_MIN;
  current_max_ = EMPTY_MAX;
  return true;
}

/**
 * @brief Adds every sample of a block.
 * @param samples  The block, oldest first.
 */
void excursion_tracker::push(std::span<const float> samples) noexcept {
  for (const float x : samples) {
    push(x);
  }
}

/**
 * @brief Whether the window holds at least one finite sample.
 *
 * @details
 * With the infinity convention, the combined maximum stays -inf only when
 * no finite sample was seen in the window.
 */
bool excursion_tracker::empty() const noexcept {
  if (segment_length_ == 0) {
    return true;  // disabled: never holds samples
  }
  // Raw combined maximum, without the "0 when empty" of maximum().
  float largest = current_max_;
  for (const float m : segment_max_) {
    largest = std::max(largest, m);
  }
  return !std::isfinite(largest);
}

/**
 * @brief Smallest finite sample of the complete segments and the current
 *        one.
 *
 * @details
 * Slots that were never written still hold +inf, so they never win the
 * std::min.  O(S).
 *
 * @return The minimum, or 0 if the window is empty.
 */
float excursion_tracker::minimum() const noexcept {
  float result = current_min_;
  for (const float m : segment_min_) {
    result = std::min(result, m);
  }
  return std::isfinite(result) ? result : 0.0f;
}

/**
 * @brief Largest finite sample of the complete segments and the current
 *        one.
 * @return The maximum, or 0 if the window is empty.
 */
float excursion_tracker::maximum() const noexcept {
  float result = current_max_;
  for (const float m : segment_max_) {
    result = std::max(result, m);
  }
  return std::isfinite(result) ? result : 0.0f;
}

}  // namespace dsp
