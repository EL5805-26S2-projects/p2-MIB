/* Compuerta de cuadros disparados del analizador de espectro.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15), ver include/instruments/spectrum_frame_gate.h.
 */

/**
 * @file spectrum_frame_gate.cpp
 * @brief Implementation of the triggered frame gate.
 */

#include "instruments/spectrum_frame_gate.h"

#include <cmath>

namespace instruments {

/// @brief Allocates the event ring and starts in the off mode.
void spectrum_frame_gate::prepare(std::size_t max_events) {
  trigger_.prepare(max_events);
  mode_ = spectrum_trigger_mode::off;
  condition_ = trigger_condition{};
  has_settings_ = false;
  held_ = false;
}

/// @brief Applies the mode and condition, restarting on a change.
void spectrum_frame_gate::configure(spectrum_trigger_mode mode,
                                    const trigger_condition& condition,
                                    index_type arm_from) {
  const bool same_mode = has_settings_ && mode == mode_;
  const bool same_condition =
      has_settings_ && condition.source == condition_.source &&
      condition.level == condition_.level && condition.edge == condition_.edge;
  mode_ = mode;
  condition_ = condition;
  has_settings_ = true;
  if (same_mode && same_condition) {
    return;
  }
  held_ = false;
  if (!same_condition) {
    trigger_.configure(condition, arm_from);  // restarts the detector
  } else {
    trigger_.reset(arm_from);  // same condition, other mode
  }
}

/// @brief Processes the source channel and drops events while retained.
void spectrum_frame_gate::process(std::span<const float> a,
                                  std::span<const float> b,
                                  index_type first_index) noexcept {
  if (mode_ == spectrum_trigger_mode::off) {
    return;
  }
  trigger_.process(a, b, first_index);
  if (mode_ == spectrum_trigger_mode::single && held_) {
    trigger_.clear();
  }
}

/**
 * @brief Returns the oldest event whose window is complete.
 *
 * @details
 * The first sample after a crossing at position p is floor(p) + 1, so a
 * sample exactly on the crossing is never used.  If that sample is older
 * than the history, the window can no longer be completed and the event is
 * discarded; if the window extends beyond the newest sample, the event is
 * kept until more signal arrives.
 *
 * @param history_begin  Oldest sample still available.
 * @param history_end    One past the newest sample available.
 * @param window_length  Samples of the spectrum window (N).
 * @return The next window, or nothing.
 */
std::optional<spectrum_frame_gate::window> spectrum_frame_gate::next(
    index_type history_begin, index_type history_end,
    std::size_t window_length) noexcept {
  if (mode_ == spectrum_trigger_mode::off || window_length == 0 ||
      (mode_ == spectrum_trigger_mode::single && held_)) {
    return std::nullopt;
  }
  while (const auto position = trigger_.oldest()) {
    const auto first = static_cast<index_type>(std::floor(*position)) + 1;
    const auto end = first + static_cast<index_type>(window_length);
    if (first < history_begin) {
      trigger_.pop();  // its window is no longer in the history
      continue;
    }
    if (end > history_end) {
      return std::nullopt;  // wait for the rest of the window
    }
    trigger_.pop();
    if (mode_ == spectrum_trigger_mode::single) {
      held_ = true;
      trigger_.clear();
    }
    return window{first, end, *position};
  }
  return std::nullopt;
}

/// @brief Forgets the retained frame and arms from @p arm_from.
void spectrum_frame_gate::rearm(index_type arm_from) noexcept {
  held_ = false;
  trigger_.arm_from(arm_from);
}

}  // namespace instruments
