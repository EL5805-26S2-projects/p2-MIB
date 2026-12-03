/* Compuerta de cuadros disparados del analizador de espectro.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15), ver include/instruments/spectrum_frame_gate.h.
 *
 * Modificación: eventos de scope_trigger y cuadro más reciente en modo
 * normal.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: ver include/instruments/spectrum_frame_gate.h.
 */

/**
 * @file spectrum_frame_gate.cpp
 * @brief Implementation of the triggered frame gate.
 */

#include "instruments/spectrum_frame_gate.h"

#include <cmath>
#include <limits>

namespace instruments {

/// @brief Sizes the trigger and starts in the off mode.
void spectrum_frame_gate::prepare(double sample_rate, double history_seconds) {
  trigger_.prepare(sample_rate, history_seconds);
  mode_ = spectrum_trigger_mode::off;
  condition_ = trigger_condition{};
  has_settings_ = false;
  held_ = false;
  last_used_.reset();
}

/**
 * @brief Applies the mode and condition, restarting on a change.
 *
 * @details
 * scope_trigger::configure() restarts its detector, so it is called only
 * when the condition really changes: a view or quantity change repeats the
 * same trigger settings and must not lose an edge in progress.  It forgets
 * the learned signal only for a new source; for a new level or slope the
 * old events were crossings of another condition, so arm() drops them.
 */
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
  if (!same_condition) {
    trigger_.configure(condition);
  }
  arm(arm_from);
}

/// @brief Runs the trigger over the source channel.
void spectrum_frame_gate::process(std::span<const float> a,
                                  std::span<const float> b,
                                  index_type first_index) noexcept {
  trigger_.process(trigger_.source() == channel::a ? a : b, first_index);
}

/**
 * @brief Returns the window of the event chosen by the mode.
 *
 * @details
 * The first sample after a crossing at position p is floor(p) + 1, so a
 * sample exactly on the crossing is never used.
 */
std::optional<spectrum_frame_gate::window> spectrum_frame_gate::next(
    index_type history_begin, index_type history_end,
    std::size_t window_length) noexcept {
  if (mode_ == spectrum_trigger_mode::off || window_length == 0 || held_) {
    return std::nullopt;
  }
  const auto position = choose(history_begin, history_end, window_length);
  if (!position) {
    return std::nullopt;
  }
  last_used_ = *position;
  held_ = mode_ == spectrum_trigger_mode::single;
  const auto first = static_cast<index_type>(std::floor(*position)) + 1;
  return window{first, first + static_cast<index_type>(window_length),
                *position};
}

/// @brief Forgets the retained frame and arms from @p arm_from.
void spectrum_frame_gate::rearm(index_type arm_from) noexcept {
  if (mode_ == spectrum_trigger_mode::single) {
    arm(arm_from);
  }
}

/**
 * @brief Picks the event of the next window.
 *
 * @details
 * The window [floor(p) + 1, floor(p) + 1 + N) lies in the history when
 * floor(p) >= history_begin - 1, i.e. p >= history_begin - 1, and when
 * floor(p) + 1 + N <= history_end, i.e. p < history_end - N.  The largest
 * double below history_end - N turns the second bound into the inclusive
 * limit that scope_trigger expects.
 *
 * Normal mode takes the newest such event, so it shows the latest triggered
 * frame (as the oscilloscope does) and skips events that are already older.
 * Single mode takes the oldest, which arm() made the first one after the
 * arming.
 *
 * @return Its position, or nothing.
 */
std::optional<double> spectrum_frame_gate::choose(
    index_type history_begin, index_type history_end,
    std::size_t window_length) const noexcept {
  const auto from = static_cast<double>(history_begin - 1);
  const double limit = std::nextafter(
      static_cast<double>(history_end - static_cast<index_type>(window_length)),
      -std::numeric_limits<double>::infinity());
  if (mode_ == spectrum_trigger_mode::single) {
    return trigger_.first_between(from, limit);
  }
  const auto newest = trigger_.latest_until(limit);
  if (!newest || *newest < from || (last_used_ && *newest <= *last_used_)) {
    return std::nullopt;
  }
  return newest;
}

/// @brief Discards the pending events and counts those from @p arm_from on.
void spectrum_frame_gate::arm(index_type arm_from) noexcept {
  held_ = false;
  last_used_.reset();
  trigger_.arm_from(static_cast<double>(arm_from));
}

}  // namespace instruments
