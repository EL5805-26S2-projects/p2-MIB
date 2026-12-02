/* Refinamiento del instante de un cruce por nivel: busca la raíz de
 * x(t) - L sobre la señal reconstruida con interpolación de banda limitada,
 * partiendo del cruce aproximado del detector.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: La interpolación lineal entre dos muestras se equivoca en
 * varios microsegundos con senoidales rápidas y el nivel lejos de cero;
 * NFR-6 pide 1 µs de 1 a 10 kHz (M1-02).  El analizador lo reutiliza para
 * referir la fase al disparo (M3-02).
 */

/**
 * @file crossing_refiner.h
 * @brief Sub-sample refinement of a level crossing on the band-limited
 *        signal.
 */

#ifndef DSP_CROSSING_REFINER_H
#define DSP_CROSSING_REFINER_H

#include "dsp/sample_history.h"
#include "dsp/trigger_detector.h"
#include "dsp/windowed_sinc_interpolator.h"

namespace dsp {

/// Bracket width, in samples, at which the refinement stops.
inline constexpr double CROSSING_TOLERANCE = 1e-6;
/// Most iterations of the root search.
inline constexpr int CROSSING_MAX_ITERATIONS = 50;

/**
 * @brief Moves an approximate crossing to where the band-limited signal
 *        really crosses the level.
 *
 * @details
 * The detector interpolates linearly between two samples, i.e. it takes
 * the chord between them as the signal.  A sine is curved, so the chord
 * crosses the level at a slightly different instant.  For 10 kHz sampled
 * at 44.1 kHz (4.4 samples per period) and the level at half the
 * amplitude the error is several microseconds.
 *
 * The continuous signal is x(t) as rebuilt by @p interpolator, and the
 * crossing is the root of
 *
 *   g(t) = s (x(t) - L),   s = +1 for a rising slope, -1 for a falling one,
 *
 * which goes from negative (before the crossing) to non-negative (after).
 * The root is first bracketed between two integer positions a < b with
 * g(a) < 0 <= g(b), trying [n, n+1], then [n-1, n+2] and [n-2, n+3] around
 * n = floor(coarse); at integer positions x(t) is exactly the sample, so
 * the first bracket is the one the detector itself used.  Then the
 * bracket is shrunk with the Illinois variant of the false-position
 * method (see the .cpp) until it is narrower than CROSSING_TOLERANCE
 * samples (about 20 ps at 48 kHz).
 *
 * If no bracket is found (for instance the coarse position came from a
 * smoothed signal and the raw one crosses farther away), the coarse
 * position is returned unchanged.
 *
 * For an exact result the history must hold K samples on both sides of
 * the crossing (K = interpolator half width).  No allocation.
 *
 * @param interpolator  Band-limited interpolator.
 * @param history       Samples of the trigger's source channel.
 * @param coarse        Approximate position of the crossing (absolute
 *                      samples), e.g. trigger_event::position().
 * @param level         Level L.
 * @param slope         Direction of the crossing.
 * @return The refined position, in absolute samples.
 */
[[nodiscard]] double refine_crossing(
    const windowed_sinc_interpolator& interpolator,
    const sample_history& history, double coarse, float level,
    trigger_slope slope) noexcept;

}  // namespace dsp

#endif  // DSP_CROSSING_REFINER_H
