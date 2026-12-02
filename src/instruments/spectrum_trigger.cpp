/* Adaptador del detector de disparo del osciloscopio para el analizador de
 * espectro.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15), ver include/instruments/spectrum_trigger.h.
 */

/**
 * @file spectrum_trigger.cpp
 * @brief Implementation of the spectrum analyzer's trigger events.
 */

#include "instruments/spectrum_trigger.h"

#include <algorithm>

namespace instruments {

namespace {

/// The detector's slope for the interface's slope.
dsp::trigger_slope to_dsp(slope edge) noexcept {
  return edge == slope::rising ? dsp::trigger_slope::rising
                               : dsp::trigger_slope::falling;
}

}  // namespace

/**
 * @brief Allocates the ring, bounded so that fast signals cannot grow it
 *        without limit.
 *
 * @param max_events  Desired number of slots; clamped to
 *                    [MIN_EVENTS, MAX_EVENTS].
 */
void spectrum_trigger::prepare(std::size_t max_events) {
  events_.assign(std::clamp(max_events, MIN_EVENTS, MAX_EVENTS), 0.0);
  clear();
  detector_.reset();
  condition_ = trigger_condition{};
  has_condition_ = false;
  armed_from_ = 0;
}

/**
 * @brief Applies a condition.
 *
 * @details
 * Repeating the same condition is common while the user changes unrelated
 * settings, so it keeps the detector and the pending events.  A different
 * one starts over: the detector state belongs to the old level, slope or
 * source, and old events must not produce frames with the new settings.
 *
 * @param condition  New condition.
 * @param arm_from   First absolute position that counts.
 */
void spectrum_trigger::configure(const trigger_condition& condition,
                                 index_type arm_from) {
  const bool changed =
      !has_condition_ || condition.source != condition_.source ||
      condition.level != condition_.level || condition.edge != condition_.edge;
  condition_ = condition;
  has_condition_ = true;
  if (!changed) {
    return;
  }
  detector_.configure(condition.level, to_dsp(condition.edge), 0.0F);
  clear();
  armed_from_ = arm_from;
}

/**
 * @brief Forgets the signal and its events.
 *
 * @param arm_from  First absolute position that counts.
 */
void spectrum_trigger::reset(index_type arm_from) {
  detector_.reset();
  clear();
  armed_from_ = arm_from;
}

/**
 * @brief Discards the stored events without restarting the detector.
 *
 * @param arm_from  First absolute position that counts.
 */
void spectrum_trigger::arm_from(index_type arm_from) {
  clear();
  armed_from_ = arm_from;
}

/**
 * @brief Runs the detector over one block of the source channel.
 *
 * @param samples      Block, oldest first.
 * @param first_index  Absolute index of samples[0].
 */
void spectrum_trigger::process(std::span<const float> samples,
                               index_type first_index) noexcept {
  detector_.process(samples, first_index, [this](const dsp::trigger_event& e) {
    store(e.position());
  });
}

/**
 * @brief Chooses the configured source channel and runs the detector.
 *
 * @param a            Samples of channel A.
 * @param b            Samples of channel B.
 * @param first_index  Absolute index of a[0] and b[0].
 */
void spectrum_trigger::process(std::span<const float> a,
                               std::span<const float> b,
                               index_type first_index) noexcept {
  process(condition_.source == channel::a ? a : b, first_index);
}

/**
 * @brief Stores a crossing if it is inside the armed range.
 *
 * @details
 * The ring overwrites its oldest slot when full.  For a trigger that fires
 * faster than frames can be computed this drops old events, never the
 * newest ones, so the analyzer keeps up with the signal it is receiving.
 *
 * @param position  Absolute position of the crossing.
 */
void spectrum_trigger::store(double position) noexcept {
  if (events_.empty() || position < static_cast<double>(armed_from_)) {
    return;
  }
  if (count_ < events_.size()) {
    events_[(head_ + count_) % events_.size()] = position;
    ++count_;
    return;
  }
  events_[head_] = position;
  head_ = (head_ + 1) % events_.size();
}

/// @brief Oldest stored crossing, or nothing if the ring is empty.
std::optional<double> spectrum_trigger::oldest() const noexcept {
  if (count_ == 0) {
    return std::nullopt;
  }
  return events_[head_];
}

/// @brief Removes the oldest crossing, if any.
void spectrum_trigger::pop() noexcept {
  if (count_ == 0) {
    return;
  }
  head_ = (head_ + 1) % events_.size();
  --count_;
}

/// @brief Removes every stored crossing.
void spectrum_trigger::clear() noexcept {
  head_ = 0;
  count_ = 0;
}

}  // namespace instruments
