/* Osciloscopio de dos canales del grupo: historial de 10 s de A y B,
 * disparo con histéresis e instante refinado entre muestras, modos
 * inactivo, automático, normal y único, traza mín/máx por píxel o de banda
 * limitada, exploración con el instrumento detenido y autoescala.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M1.
 *
 * Modificación: historial de los últimos 10 s de A y B.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los cuadros se arman alrededor del disparo y se exploran con
 * el osciloscopio detenido, así que necesitan la señal reciente de ambos
 * canales (FR-6, FR-7, M1-01).
 *
 * Modificación: modos de disparo y armado del cuadro.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: render() entrega cuadros sincronizados con el disparo según
 * el modo inactivo, automático, normal o único, y rearm() vuelve a armar
 * el modo único (FR-8, NFR-16, M1-03).
 *
 * Modificación: instante de disparo refinado sobre la señal de banda
 * limitada.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la traza cruce el nivel a no más de 1 µs de la posición
 * del disparo en pantalla (NFR-6, M1-02).
 *
 * Modificación: exploración del historial con el osciloscopio detenido.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Detenido, el último cuadro se vuelve a dibujar con las
 * escalas y desplazamientos nuevos sobre el historial congelado (FR-6,
 * FR-7, M1-03).
 *
 * Modificación: autoescala.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: autoscale() propone escalas, posición vertical y nivel de
 * disparo a partir de la señal reciente (FR-9, NFR-8, M1-06).
 *
 * Modificación: descripción del encabezado, que todavía decía «esqueleto
 * inicial».
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: el encabezado describía la clase vacía de M0 y no lo que
 * hace el instrumento terminado.
 */

/**
 * @file mib_oscilloscope.cpp
 * @brief Implementation of the group's oscilloscope.
 */

#include "instruments/mib_oscilloscope.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#include "dsp/crossing_refiner.h"

namespace instruments {

/**
 * @brief Sizes both histories for the new sampling rate.
 *
 * @details
 * Input: the sampling rate F_s reported by the audio server (never a
 * fixed value, CON-6).
 * Effect: each history gets room for
 *   N = ceil((HISTORY_SECONDS + HISTORY_MARGIN_SECONDS) * F_s)
 * samples (rounded up to a power of two by dsp::sample_history), and
 * every sample received before is discarded, as the interface asks.
 * The trigger is sized for the same history and the trace buffers for the
 * current width, and no frame is pending any more.
 * Restriction: allocates, so it is called once before the signal starts,
 * never from the audio thread.
 *
 * Example: at 48 kHz, N = ceil(10.5 * 48000) = 504000, stored in
 * 2^19 = 524288 slots, about 10.9 s; 2 MiB per channel.
 *
 * @param sample_rate  Sampling rate F_s, in Hz.
 * @throws std::invalid_argument if @p sample_rate is not finite and
 *         positive.
 */
void mib_oscilloscope::prepare(double sample_rate) {
  if (!std::isfinite(sample_rate) || sample_rate <= 0.0) {
    throw std::invalid_argument("mib_oscilloscope: invalid sample rate");
  }
  sample_rate_ = sample_rate;

  // Samples needed to cover the explorable history plus its margin.
  const auto samples = static_cast<std::size_t>(
      std::ceil((HISTORY_SECONDS + HISTORY_MARGIN_SECONDS) * sample_rate));
  for (auto& history : history_) {
    history.reserve(samples);  // also empties it and restarts the indices
  }
  trigger_.prepare(sample_rate, HISTORY_SECONDS + HISTORY_MARGIN_SECONDS);
  trigger_.configure(settings_.trigger);
  builder_.reserve(settings_.width);
  has_frame_ = false;
  dirty_ = true;
  single_done_ = false;
}

/**
 * @brief Stores the new settings and updates what depends on them.
 *
 * @details
 * - Restart: while stopped the histories do not receive samples, so the
 *   signal has a gap there.  If the old samples were kept, the next frames
 *   would join two pieces of signal recorded at different times, and the
 *   trigger could find a false crossing at the joint.  So, going from
 *   stopped to running, the histories and the trigger start over.
 * - Trigger condition: passed to the trigger only when it changes, since
 *   reconfiguring restarts its detector and could lose an event.
 * - Single mode: entering it arms it, like rearm().
 * - Any change marks the frame as outdated (dirty_), so the next render()
 *   draws it again with the new scales even if no new signal arrived.
 *
 * Allocates only if the width grows (trace buffers).
 *
 * @param settings  New settings (copied).
 */
void mib_oscilloscope::configure(const scope_settings& settings) {
  const bool restarting = !settings_.running && settings.running;
  const trigger_condition& old_trigger = settings_.trigger;
  const bool trigger_changed = settings.trigger.source != old_trigger.source ||
                               settings.trigger.level != old_trigger.level ||
                               settings.trigger.edge != old_trigger.edge;
  const bool entering_single =
      settings.trigger_mode == scope_trigger_mode::single &&
      settings_.trigger_mode != scope_trigger_mode::single;

  settings_ = settings;
  builder_.reserve(settings_.width);
  if (restarting) {
    for (auto& history : history_) {
      history.clear();
    }
    trigger_.reset();
    has_frame_ = false;
  }
  if (trigger_changed) {
    trigger_.configure(settings_.trigger);
  }
  if (entering_single) {
    arm_single();
  }
  dirty_ = true;
}

/**
 * @brief Appends a block of both channels to the histories.
 *
 * @details
 * Input: consecutive samples of A and B, any number (zero included).
 * Effect: while running, both histories advance by the same number of
 * samples, so A and B stay aligned index by index (NFR-2), and the trigger
 * looks for events in the source channel; while stopped, nothing changes
 * (FR-7).
 * Restrictions: no allocation, no locks (it runs on every block of the
 * instrument thread).
 *
 * Design decision: the interface promises spans of equal length; if they
 * ever differ only the common length is stored, because pushing different
 * amounts would misalign the two channels for the rest of the run.
 *
 * @param a  Samples of channel A.
 * @param b  Samples of channel B.
 */
void mib_oscilloscope::push(std::span<const float> a,
                            std::span<const float> b) {
  if (!settings_.running) {
    return;  // stopped: the frame on screen must not change
  }
  const std::size_t count = std::min(a.size(), b.size());
  const std::int64_t first = end_index();  // index of a[0] and b[0]
  history_[index(channel::a)].push(a.first(count));
  history_[index(channel::b)].push(b.first(count));
  // The trigger watches the source channel as the samples arrive.
  const std::span<const float> source = trigger_.source() == channel::a ? a : b;
  trigger_.process(source.first(count), first);
}

/**
 * @brief Produces the frame of the current mode if a new one is due.
 *
 * @details
 * 1. Without a sampling rate (no prepare()) there is nothing to draw.
 * 2. Stopped: the histories are frozen, so the only reason for a new
 *    frame is new settings (scales, displacements, visible channels,
 *    width).  The last frame is drawn again around its own reference
 *    instant with them, which is what lets the user explore the stopped
 *    signal (FR-7); with a negative horizontal_position the screen moves
 *    back along the whole history (FR-6).  If no frame was drawn before
 *    stopping, a free-run frame at the newest samples is drawn instead.
 * 3. Running: choose_reference() picks the reference instant for the mode,
 *    or none if the frame on screen is still the right one.  In normal and
 *    single modes, if the settings changed but no new event is due, the
 *    last frame is drawn again around its reference with the new scales.
 * 4. build_frame() fills the traces; the frame is recorded as the last one.
 *
 * @param frame  Filled when the function returns true.
 * @return True if a new frame was handed over.
 */
bool mib_oscilloscope::render(scope_frame& frame) {
  if (!(sample_rate_ > 0.0)) {
    return false;
  }
  const screen_offsets screen = offsets();
  std::optional<frame_choice> choice;
  if (!settings_.running) {
    if (!dirty_) {
      return false;  // frozen signal, same settings: same frame
    }
    if (has_frame_) {
      choice = last_;
    } else if (end_index() > 0) {
      choice = frame_choice{completion_limit(screen), false};
    }
  } else {
    choice = choose_reference(screen);
    if (!choice && dirty_ && has_frame_) {
      choice = last_;  // same reference, new settings
    }
  }
  if (!choice) {
    return false;
  }
  build_frame(*choice, screen, frame);
  if (settings_.trigger_mode == scope_trigger_mode::single &&
      choice->triggered) {
    single_done_ = true;
  }
  return true;
}

/**
 * @brief Screen edges relative to the reference instant, in samples.
 *
 * @details
 * With S = HORIZONTAL_DIVISIONS * s/div (seconds on screen):
 *
 *   left  = (horizontal_position - trigger_position * S) * F_s
 *   right = left + S * F_s
 *
 * e.g. 1 ms/div, trigger in the middle, no displacement: S = 10 ms and the
 * screen goes from 5 ms before to 5 ms after the reference.
 *
 * @return Left and right offsets, in samples.
 */
mib_oscilloscope::screen_offsets mib_oscilloscope::offsets() const noexcept {
  const double seconds = static_cast<double>(HORIZONTAL_DIVISIONS) *
                         settings_.seconds_per_division;
  const double left =
      (settings_.horizontal_position - settings_.trigger_position * seconds) *
      sample_rate_;
  return {left, left + seconds * sample_rate_};
}

/**
 * @brief Latest reference whose frame the history can already complete.
 *
 * @details
 * The frame of reference r needs every sample up to its right edge
 * r + right, plus K more for the interpolation around it.  The newest
 * sample is end_index() - 1, so r is usable when
 *
 *   r + right + K <= end_index() - 1   <=>   r <= end_index() - 1 - K - right
 *
 * @param screen  Screen offsets.
 * @return The largest usable reference position.
 */
double mib_oscilloscope::completion_limit(
    const screen_offsets& screen) const noexcept {
  const auto margin = static_cast<double>(interpolator_.half_width());
  return static_cast<double>(end_index() - 1) - margin - screen.right;
}

/**
 * @brief Reference instant for the current mode.
 *
 * @details
 * The free-run reference is the completion limit itself: the screen then
 * ends K samples before the newest one, as late as it can be drawn
 * exactly.
 *
 * - off: a free-run frame whenever new samples arrived or the settings
 *   changed (a new frame for every push(), NFR-16).
 * - automatic: the newest completable event if it was not drawn yet (or
 *   the settings changed); otherwise, if FREE_RUN_PERIOD_SECONDS of
 *   signal passed since the last frame, a free-run frame, so the screen
 *   never freezes and NFR-16 holds; otherwise none.
 * - normal: the newest completable event if it was not drawn yet.
 * - single: once armed, the first completable event after the arming
 *   instant; none after it was drawn (until rearm()).
 *
 * @param screen  Screen offsets.
 * @return The reference and whether it is a trigger event, or nothing if
 *         the frame on screen is still the right one.
 */
std::optional<mib_oscilloscope::frame_choice>
mib_oscilloscope::choose_reference(
    const screen_offsets& screen) const noexcept {
  if (end_index() == 0) {
    return std::nullopt;  // no signal yet
  }
  const double limit = completion_limit(screen);
  const frame_choice free_run{limit, false};
  // A drawn event is "new" if it is not the reference of the last frame.
  const auto is_new = [this](double event) {
    return dirty_ || !has_frame_ || !last_.triggered ||
           event != last_.reference;
  };

  switch (settings_.trigger_mode) {
    case scope_trigger_mode::off:
      if (dirty_ || !has_frame_ || end_index() != last_frame_end_) {
        return free_run;
      }
      return std::nullopt;

    case scope_trigger_mode::automatic: {
      const auto event = trigger_.latest_until(limit);
      if (event && is_new(*event)) {
        return frame_choice{*event, true};
      }
      const auto period = FREE_RUN_PERIOD_SECONDS * sample_rate_;
      if (dirty_ || !has_frame_ ||
          static_cast<double>(end_index() - last_frame_end_) >= period) {
        return free_run;
      }
      return std::nullopt;
    }

    case scope_trigger_mode::normal: {
      const auto event = trigger_.latest_until(limit);
      if (event && is_new(*event)) {
        return frame_choice{*event, true};
      }
      return std::nullopt;
    }

    case scope_trigger_mode::single: {
      if (single_done_) {
        return std::nullopt;
      }
      // arm_from() already discarded the events before the arming.
      const auto event =
          trigger_.first_between(std::numeric_limits<double>::lowest(), limit);
      if (event) {
        return frame_choice{*event, true};
      }
      return std::nullopt;
    }
  }
  return std::nullopt;
}

/**
 * @brief Fills the traces around @p choice and records the frame.
 *
 * @details
 * The visible window in absolute samples starts at reference + left and
 * spans right - left samples; scope_trace_builder turns it into the
 * polyline of each visible channel (min/max or band-limited, see there).
 * Hidden channels get an empty trace, as the interface asks.
 *
 * For a trigger event, the reference is first refined with
 * dsp::refine_crossing() on the band-limited signal of the source
 * channel: the detector's position comes from a straight line between two
 * samples, which misses the real crossing of a curved signal by up to a
 * few microseconds; the refined one makes the trace cross the level at
 * time 0 within 1 µs (NFR-6).  It is done here and not when the event is
 * found because the refinement needs K samples after the crossing, which
 * are guaranteed only once the frame can be completed.  last_ keeps the
 * unrefined position, the one scope_trigger returns, so that render() can
 * recognize an event already drawn.
 *
 * @param choice  Reference instant and whether it is a trigger event.
 * @param screen  Screen offsets.
 * @param frame   Receives the traces.
 */
void mib_oscilloscope::build_frame(const frame_choice& choice,
                                   const screen_offsets& screen,
                                   scope_frame& frame) {
  double reference = choice.reference;
  if (choice.triggered) {
    const trigger_condition& t = settings_.trigger;
    reference = dsp::refine_crossing(
        interpolator_, history_[index(t.source)], reference, t.level,
        t.edge == slope::rising ? dsp::trigger_slope::rising
                                : dsp::trigger_slope::falling);
  }
  const scope_window window{reference + screen.left, screen.right - screen.left,
                            reference, sample_rate_, settings_.width};
  for (std::size_t c = 0; c < CHANNEL_COUNT; ++c) {
    if (settings_.visible[c]) {
      builder_.build(history_[c], interpolator_, window, frame.traces[c]);
    } else {
      frame.traces[c].clear();
    }
  }
  frame.triggered = choice.triggered;

  has_frame_ = true;
  last_ = choice;
  last_frame_end_ = end_index();
  dirty_ = false;
}

/**
 * @brief Arms single mode from the newest sample on.
 *
 * @details
 * Events already seen do not count: only crossings at or after the next
 * sample can produce the single frame.
 */
void mib_oscilloscope::arm_single() noexcept {
  single_done_ = false;
  trigger_.arm_from(static_cast<double>(end_index()));
}

/**
 * @brief Proposes settings for the recent signal.
 *
 * @details
 * Delegates to scope_autoscaler, which measures the last 0.25 s of the
 * histories (frozen ones too, if stopped).  The interface asks for a
 * proposal only: the caller decides whether to configure() it.
 *
 * @return The proposal.
 */
scope_settings mib_oscilloscope::autoscale() {
  return autoscaler_.propose(history_, sample_rate_, settings_);
}

/**
 * @brief Arms single mode again.
 *
 * @details
 * The frame on screen stays until the next event after this call.  In
 * other modes it has no visible effect.
 */
void mib_oscilloscope::rearm() {
  arm_single();
}

}  // namespace instruments
