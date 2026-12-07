/* Analizador de espectro de dos canales del grupo: magnitud calibrada de
 * X, Y o ambos en los puntos de la vista lineal o logarítmica, disparo
 * normal y único, fase referida al instante de disparo y respuesta en
 * frecuencia H = Y/X promediada.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M2 y M3.
 *
 * Modificación: producción de cuadros de X, Y y ambos.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26 (M2-05), ver include/instruments/mib_spectrum_analyzer.h.
 *
 * Modificación: la vista de los ajustes con dsp::view_of().
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28: la GUI y el instrumento la toman con la misma función
 * (DRY).
 *
 * Modificación: disparador en los modos normal y único.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #31 (FR-15): la ruta inactiva queda intacta y solo los modos
 * disparados consultan spectrum_frame_gate.
 *
 * Modificación: el disparador se alimenta en todos los modos y se dimensiona
 * en segundos de historial.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: spectrum_frame_gate usa ahora scope_trigger, cuyo disparo
 * adaptativo necesita una ventana de señal para asentarse; así ya está
 * listo cuando el usuario sale del modo inactivo.
 *
 * Modificación: fase de X y Y referida al instante de disparo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02), ver include/instruments/mib_spectrum_analyzer.h.
 *
 * Modificación: respuesta en frecuencia H de la ruta.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03), ver include/instruments/mib_spectrum_analyzer.h.
 *
 * Modificación: H con disparo promedia todas las ventanas posteriores al
 * disparo.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #36 (M3-06), ver include/instruments/mib_spectrum_analyzer.h.
 *
 * Modificación: descripción del encabezado, que todavía decía «esqueleto
 * inicial».
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: el encabezado describía la clase vacía de M0 y no lo que
 * hace el instrumento terminado.
 */

/**
 * @file mib_spectrum_analyzer.cpp
 * @brief Implementation of the group's spectrum analyzer.
 */

#include "instruments/mib_spectrum_analyzer.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <stdexcept>

#include "dsp/cell_peaks.h"
#include "dsp/crossing_refiner.h"
#include "dsp/trigger_phase.h"

namespace instruments {

namespace {

using index_type = dsp::sample_history::index_type;
using dsp::view_of;

}  // namespace

void mib_spectrum_analyzer::prepare(double sample_rate) {
  if (!std::isfinite(sample_rate) || sample_rate <= 0.0) {
    throw std::invalid_argument("mib_spectrum_analyzer: invalid sample rate");
  }
  sample_rate_ = sample_rate;
  for (auto& history : history_) {
    // Also empties it and restarts the indices at 0.
    history.reserve(spectrum_analyzer_policy::history_length(sample_rate));
  }
  rebuild();
  last_end_.reset();
  dirty_ = true;
  gate_.prepare(sample_rate,
                static_cast<double>(
                    spectrum_analyzer_policy::history_length(sample_rate)) /
                    sample_rate);
  gate_.configure(settings_.trigger_mode, settings_.trigger,
                  history_[CHANNEL_A].end_index());
  last_trigger_position_.reset();
}

void mib_spectrum_analyzer::configure(const spectrum_settings& settings) {
  const bool new_view = view_of(settings) != view_of(settings_);
  // A triggered H must average only windows after trigger events (FR-15),
  // and a new quantity starts a new measurement.
  const bool new_measurement = settings.quantity != settings_.quantity ||
                               settings.trigger_mode != settings_.trigger_mode;
  settings_ = settings;
  if (new_measurement) {
    restart_response();
  }
  if (sample_rate_ > 0.0 && (new_view || !estimator_)) {
    rebuild();
  }
  // The next render() hands over a frame with these settings at once.
  dirty_ = true;
  gate_.configure(settings_.trigger_mode, settings_.trigger,
                  history_[CHANNEL_A].end_index());
  if (settings_.trigger_mode == spectrum_trigger_mode::off) {
    last_trigger_position_.reset();
  }
}

void mib_spectrum_analyzer::push(std::span<const float> a,
                                 std::span<const float> b) {
  history_[CHANNEL_A].push(a);
  history_[CHANNEL_B].push(b);
  gate_.process(
      a, b,
      history_[CHANNEL_A].end_index() - static_cast<index_type>(a.size()));
}

bool mib_spectrum_analyzer::render(spectrum_frame& frame) {
  if (!estimator_) {
    return false;
  }
  // Trigger modes normal and single (FR-15): frames only from a window
  // that starts after a trigger event.  The off path below is untouched.
  if (settings_.trigger_mode != spectrum_trigger_mode::off) {
    return render_triggered(frame);
  }
  if (settings_.quantity == spectrum_quantity::response) {
    return render_response(frame);
  }
  // Newest multiple of the hop: frames do not depend on how the samples
  // were split into push() calls.
  const auto hop = static_cast<index_type>(timing_.hop_length);
  const index_type end = history_[CHANNEL_A].end_index() / hop * hop;
  if (end == 0) {
    return false;  // not one hop of signal yet
  }
  if (!dirty_ && last_end_ && end <= *last_end_) {
    return false;  // the same frame as the last one handed over
  }

  switch (settings_.quantity) {
    case spectrum_quantity::input:
      compute_channel(CHANNEL_A, end, frame.points);
      frame.output_points.clear();
      break;
    case spectrum_quantity::output:
      compute_channel(CHANNEL_B, end, frame.points);
      frame.output_points.clear();
      break;
    case spectrum_quantity::both:
      compute_channel(CHANNEL_A, end, frame.points);
      compute_channel(CHANNEL_B, end, frame.output_points);
      break;
    case spectrum_quantity::response:
      return false;  // handled above
  }
  // No trigger until milestone M3, so the phases mean nothing (FR-14).
  frame.phase_valid = false;
  frame.triggered = false;
  last_end_ = end;
  dirty_ = false;
  return true;
}

void mib_spectrum_analyzer::rearm() {
  gate_.rearm(history_[CHANNEL_A].end_index());
  if (settings_.trigger_mode == spectrum_trigger_mode::single) {
    restart_response();
  }
}

void mib_spectrum_analyzer::restart_response() noexcept {
  response_.reset();
  response_start_.reset();
  response_held_ = false;
}

/**
 * @brief Computes the next window chosen by the trigger gate.
 *
 * @details
 * The window starts at the first sample after a crossing and has the same
 * length N as an off frame.  compute_channel() receives its end, so the
 * samples used are exactly [first, first + N): consecutive and aligned in
 * both channels.  The crossing position is kept for the phase work of a
 * later issue (FR-14).
 *
 * @param frame  Filled when the function returns true.
 * @return True if a triggered window was complete and computed.
 */
bool mib_spectrum_analyzer::render_triggered(spectrum_frame& frame) {
  if (settings_.quantity == spectrum_quantity::response) {
    return render_triggered_response(frame);
  }
  const auto window =
      gate_.next(history_[CHANNEL_A].begin_index(),
                 history_[CHANNEL_A].end_index(), timing_.window_length);
  if (!window) {
    return false;
  }
  const double trigger = refined_trigger(*window);
  switch (settings_.quantity) {
    case spectrum_quantity::input:
      compute_channel(CHANNEL_A, window->end, frame.points, trigger);
      frame.output_points.clear();
      break;
    case spectrum_quantity::output:
      compute_channel(CHANNEL_B, window->end, frame.points, trigger);
      frame.output_points.clear();
      break;
    case spectrum_quantity::both:
      compute_channel(CHANNEL_A, window->end, frame.points, trigger);
      compute_channel(CHANNEL_B, window->end, frame.output_points, trigger);
      break;
    case spectrum_quantity::response:
      return false;  // handled above
  }
  // Both channels refer their phase to the same trigger instant (FR-14).
  frame.phase_valid = true;
  frame.triggered = true;
  last_trigger_position_ = trigger;
  return true;
}

/**
 * @brief Averages the pending windows of H and hands over a frame when
 *        new ones came in or the settings changed.
 *
 * @param frame  Filled when the function returns true.
 * @return True if a frame was handed over.
 */
bool mib_spectrum_analyzer::render_response(spectrum_frame& frame) {
  const std::size_t added =
      response_.catch_up(history_[CHANNEL_A], history_[CHANNEL_B],
                         history_[CHANNEL_A].end_index());
  if (response_.count() == 0 || (added == 0 && !dirty_)) {
    return false;
  }
  fill_response(frame);
  frame.triggered = false;
  dirty_ = false;
  return true;
}

/**
 * @brief Triggered frame of H.
 *
 * @details
 * FR-15 asks that a frame use only samples after a trigger event.  Every
 * window that starts after the first event since arming does, so after
 * that event H averages all of them, as untriggered: one window alone
 * gives an H dominated by noise (19 dB of error measured with white noise
 * in single mode).  Normal mode hands over a frame per new window; single
 * mode waits until the average holds its whole memory and keeps that
 * frame until rearm().
 *
 * @param frame  Filled when the function returns true.
 * @return True if a frame was handed over.
 */
bool mib_spectrum_analyzer::render_triggered_response(spectrum_frame& frame) {
  const bool single = settings_.trigger_mode == spectrum_trigger_mode::single;
  if (single && response_held_) {
    return false;
  }
  const dsp::sample_history& a = history_[CHANNEL_A];
  if (!response_start_) {
    const auto window =
        gate_.next(a.begin_index(), a.end_index(), response_.window_length());
    if (!window) {
      return false;
    }
    response_start_ = window->first;
    last_trigger_position_ = refined_trigger(*window);
  }
  const std::size_t added = response_.catch_up(a, history_[CHANNEL_B],
                                               a.end_index(), *response_start_);
  if (response_.count() == 0 || (added == 0 && !dirty_) ||
      (single && !response_.settled())) {
    return false;
  }
  fill_response(frame);
  frame.triggered = true;
  dirty_ = false;
  response_held_ = single;
  return true;
}

/// @brief H on the points of the view; its phase needs no trigger (FR-14).
void mib_spectrum_analyzer::fill_response(spectrum_frame& frame) {
  response_.fill(grid_->points(), frame.points);
  frame.output_points.clear();
  frame.phase_valid = true;
}

/**
 * @brief Moves the crossing to where the band-limited signal crosses the
 *        level.
 *
 * @details
 * The detector's position comes from a straight line between two samples;
 * for 10 kHz at 44.1 kHz it misses the real crossing by about a
 * microsecond, i.e. 5 degrees of phase.  dsp::refine_crossing() finds it
 * on the band-limited signal, as the oscilloscope does (NFR-6).  The
 * refined instant is used only if it still precedes the first sample of
 * the window, so the frame keeps using samples after the trigger (FR-15).
 *
 * @param window  Window chosen by the gate.
 * @return The trigger instant, in absolute samples.
 */
double mib_spectrum_analyzer::refined_trigger(
    const spectrum_frame_gate::window& window) const noexcept {
  const trigger_condition& t = settings_.trigger;
  const auto& history =
      history_[t.source == channel::a ? CHANNEL_A : CHANNEL_B];
  const double refined = dsp::refine_crossing(
      interpolator_, history, window.trigger_position, t.level,
      t.edge == slope::rising ? dsp::trigger_slope::rising
                              : dsp::trigger_slope::falling);
  return refined < static_cast<double>(window.first) ? refined
                                                     : window.trigger_position;
}

void mib_spectrum_analyzer::rebuild() {
  grid_.emplace(view_of(settings_), sample_rate_);
  timing_ = spectrum_analyzer_policy::timing_for(*grid_);
  estimator_.emplace(*grid_, timing_.window_length);
  window_.resize(timing_.window_length);
  fine_.resize(estimator_->plan().size());
  cells_.resize(grid_->size());
  peaks_.resize(grid_->size());
  phases_.assign(grid_->size(), 0.0F);
  response_.rebuild(*grid_);
}

void mib_spectrum_analyzer::compute_channel(std::size_t channel, index_type end,
                                            std::vector<spectrum_point>& points,
                                            std::optional<double> trigger) {
  const dsp::sample_history& history = history_[channel];
  const auto n = static_cast<index_type>(window_.size());
  const index_type first = end - n;
  // Samples before the first one pushed count as zero (#26, decision 3):
  // frames come from the first hop on, as in the study of NFR-15.
  const auto zeros = static_cast<std::size_t>(std::max<index_type>(-first, 0));
  std::fill_n(window_.begin(), zeros, 0.0F);
  [[maybe_unused]] const bool copied = history.copy(
      std::max<index_type>(first, 0), std::span<float>(window_).subspan(zeros));
  // history_length() keeps the window of any view up to one hop back.
  assert(copied);

  estimator_->compute(window_, fine_);
  const dsp::evaluation_plan& plan = estimator_->plan();
  dsp::cell_peaks(fine_, plan.cell_offsets(), cells_, peaks_);
  if (trigger) {
    const dsp::phase_reference reference{sample_rate_, window_.size(),
                                         *trigger - static_cast<double>(first)};
    dsp::trigger_phases(fine_, plan.frequencies(), peaks_, reference, phases_);
  } else {
    std::ranges::fill(phases_, 0.0F);
  }

  const auto frequencies = grid_->points();
  points.resize(cells_.size());
  for (std::size_t k = 0; k < cells_.size(); ++k) {
    points[k] = {frequencies[k], std::abs(cells_[k]), phases_[k]};
  }
}

}  // namespace instruments
