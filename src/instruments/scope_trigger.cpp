/* Disparo del osciloscopio: aplica el disparo adaptativo al canal fuente y
 * guarda los instantes de disparo recientes para elegir con cuál armar
 * cada cuadro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Un cuadro disparado necesita las muestras posteriores al
 * disparo, que llegan después; por eso el osciloscopio recuerda los
 * eventos y elige uno cuyo cuadro ya se pueda completar (FR-8, M1-03).
 */

/**
 * @file scope_trigger.cpp
 * @brief Implementation of the oscilloscope's trigger.
 */

#include "instruments/scope_trigger.h"

#include <cmath>

namespace instruments {

namespace {

/// The detector's slope for the interface's slope.
dsp::trigger_slope to_dsp(slope edge) noexcept {
  return edge == slope::rising ? dsp::trigger_slope::rising
                               : dsp::trigger_slope::falling;
}

}  // namespace

/**
 * @brief Allocates the detector and the ring.
 *
 * @details
 * The ring must hold one event per EVENT_SPACING_SECONDS over the whole
 * history: history_seconds / spacing slots (plus a few), e.g.
 * 10.5 s / 5 ms = 2100 slots, about 17 KiB.  The excursion window is
 * WINDOW_SECONDS of signal at the given rate.
 *
 * @param sample_rate      F_s, in Hz.
 * @param history_seconds  Length of the history to cover.
 */
void scope_trigger::prepare(double sample_rate, double history_seconds) {
  trigger_.prepare(
      static_cast<std::size_t>(std::ceil(WINDOW_SECONDS * sample_rate)));
  events_.assign(static_cast<std::size_t>(
                     std::ceil(history_seconds / EVENT_SPACING_SECONDS)) +
                     4,
                 0.0);
  spacing_ = EVENT_SPACING_SECONDS * sample_rate;
  configure(condition_);
  reset();
}

/**
 * @brief Applies a new condition.
 *
 * @details
 * The adaptive trigger restarts its detector for any new condition (an
 * old armed state must not fire for a new level), but keeps the measured
 * excursion and period.  When the source channel changes, those describe
 * the other channel, and the stored events were crossings of the other
 * signal, so everything is forgotten.
 *
 * @param condition  New condition.
 */
void scope_trigger::configure(const trigger_condition& condition) noexcept {
  const bool new_source = condition.source != condition_.source;
  condition_ = condition;
  trigger_.configure(condition.level, to_dsp(condition.edge));
  if (new_source) {
    reset();
  }
}

/**
 * @brief Forgets the signal and the events.
 */
void scope_trigger::reset() noexcept {
  trigger_.reset();
  next_ = 0;
  count_ = 0;
  armed_from_ = 0.0;
  last_stored_.reset();
}

/**
 * @brief Ignores the events before @p position.
 *
 * @details
 * The events already stored are discarded, and new ones before
 * @p position will not be stored.  The spacing reference is forgotten
 * too, so the very first event at or after @p position is stored even if
 * an event happened just before it.  The detector keeps its state: an
 * edge in progress still completes.
 *
 * @param position  Absolute position from which events count.
 */
void scope_trigger::arm_from(double position) noexcept {
  armed_from_ = position;
  next_ = 0;
  count_ = 0;
  last_stored_.reset();
}

/**
 * @brief Runs the adaptive trigger over a block and stores its events.
 * @param samples      Block of the source channel.
 * @param first_index  Absolute index of samples[0].
 */
void scope_trigger::process(std::span<const float> samples,
                            std::int64_t first_index) noexcept {
  trigger_.process(
      samples, first_index,
      [this](const dsp::trigger_event& event) { store(event.position()); });
}

/**
 * @brief Keeps an event if it is far enough from the last one kept.
 *
 * @details
 * Events before armed_from_ are ignored.  An event closer than spacing_
 * to the last stored one is dropped (see the class description); the
 * ring overwrites its oldest slot when full, which is an event older than
 * the history.
 *
 * @param position  Absolute position of the event.
 */
void scope_trigger::store(double position) noexcept {
  if (events_.empty() || position < armed_from_) {
    return;
  }
  if (last_stored_ && position - *last_stored_ < spacing_) {
    return;
  }
  events_[next_] = position;
  next_ = (next_ + 1) % events_.size();
  if (count_ < events_.size()) {
    ++count_;
  }
  last_stored_ = position;
}

/**
 * @brief k-th newest stored event.
 *
 * @details
 * The newest is in the slot just before next_; going back k slots (with
 * wrap-around, adding the ring size before the modulo so the index never
 * goes negative) gives the k-th newest.
 *
 * @param k  0 for the newest; must be below count_.
 * @return Its position.
 */
double scope_trigger::newest(std::size_t k) const noexcept {
  const std::size_t size = events_.size();
  return events_[(next_ + size - 1 - k) % size];
}

/**
 * @brief Newest event at or before @p limit.
 *
 * @details
 * Stored events increase with time, so walking from the newest backwards,
 * the first one at or before the limit is the answer.  The limit is where
 * a frame can still be completed with the samples received, so this is
 * the most recent drawable event.
 *
 * @param limit  Latest position accepted.
 * @return Its position, or nothing.
 */
std::optional<double> scope_trigger::latest_until(double limit) const noexcept {
  for (std::size_t k = 0; k < count_; ++k) {
    const double p = newest(k);
    if (p <= limit) {
      return p;
    }
  }
  return std::nullopt;
}

/**
 * @brief Oldest event in [from, limit].
 *
 * @details
 * Walks backwards from the newest event and remembers the last one that
 * falls inside the interval; once an event is older than @p from, the
 * rest are older too and the walk stops.
 *
 * @param from   Earliest position accepted.
 * @param limit  Latest position accepted.
 * @return Its position, or nothing.
 */
std::optional<double> scope_trigger::first_between(
    double from, double limit) const noexcept {
  std::optional<double> found;
  for (std::size_t k = 0; k < count_; ++k) {
    const double p = newest(k);
    if (p < from) {
      break;
    }
    if (p <= limit) {
      found = p;
    }
  }
  return found;
}

}  // namespace instruments
