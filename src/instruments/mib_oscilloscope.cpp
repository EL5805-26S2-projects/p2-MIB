/* Osciloscopio de dos canales del grupo (esqueleto inicial).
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
 */

/**
 * @file mib_oscilloscope.cpp
 * @brief Implementation of the group's oscilloscope.
 */

#include "instruments/mib_oscilloscope.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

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
}

/**
 * @brief Stores the new settings.
 *
 * @details
 * Design decision: while stopped the histories do not receive samples, so
 * the signal has a gap there.  If the old samples were kept, the next
 * frames would join two pieces of signal recorded at different times, and
 * the trigger could even find a false crossing at the joint.  So, when the
 * oscilloscope goes from stopped to running, both histories are emptied
 * and the indices restart at 0.  clear() does not allocate.
 *
 * @param settings  New settings (copied).
 */
void mib_oscilloscope::configure(const scope_settings& settings) {
  const bool restarting = !settings_.running && settings.running;
  settings_ = settings;
  if (restarting) {
    for (auto& history : history_) {
      history.clear();
    }
  }
}

/**
 * @brief Appends a block of both channels to the histories.
 *
 * @details
 * Input: consecutive samples of A and B, any number (zero included).
 * Effect: while running, both histories advance by the same number of
 * samples, so A and B stay aligned index by index (NFR-2); while stopped,
 * nothing changes (FR-7).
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
  history_[index(channel::a)].push(a.first(count));
  history_[index(channel::b)].push(b.first(count));
}

/**
 * @brief Hands over no frame yet.
 * @param frame  Left untouched.
 * @return Always false until the frames are computed (M1-03).
 */
bool mib_oscilloscope::render(scope_frame& /*frame*/) {
  return false;
}

/**
 * @brief Proposes the current settings unchanged.
 * @return The settings given to configure() (the autoscale is M1-06).
 */
scope_settings mib_oscilloscope::autoscale() {
  return settings_;
}

/// @brief Nothing to rearm yet (the trigger modes are M1-03).
void mib_oscilloscope::rearm() {}

}  // namespace instruments
