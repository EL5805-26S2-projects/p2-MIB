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
 * @file crossing_refiner.cpp
 * @brief Root search of x(t) - L between samples.
 */

#include "dsp/crossing_refiner.h"

#include <cmath>

namespace dsp {

/**
 * @brief Root of g(t) = s (x(t) - L) near the coarse position.
 *
 * @details
 * Bracketing: three integer brackets of growing width are tried around
 * n = floor(coarse).  Each one must satisfy g(a) < 0 <= g(b), i.e. the
 * signal is before the level at a and at or past it at b, in the
 * direction of the slope.
 *
 * Root search (false position, Illinois variant): the chord through
 * (a, g(a)) and (b, g(b)) crosses zero at
 *
 *   c = b - g(b) (b - a) / (g(b) - g(a)),
 *
 * the same formula the detector uses between two samples, but here g(c)
 * is evaluated on the band-limited signal and c replaces the end of the
 * bracket with the same sign, so the bracket keeps the root and shrinks.
 * Plain false position can get stuck moving only one end on a curved
 * function; the Illinois rule halves the stored g of the end that stayed
 * put twice in a row, which forces the next c towards it and gives
 * superlinear convergence (about 6 to 10 evaluations here, each 32
 * multiply-adds).
 *
 * @param interpolator  Band-limited interpolator.
 * @param history       Samples of the source channel.
 * @param coarse        Approximate crossing position.
 * @param level         Level L.
 * @param slope         Direction of the crossing.
 * @return The refined position, or @p coarse if no bracket was found.
 */
double refine_crossing(const windowed_sinc_interpolator& interpolator,
                       const sample_history& history, double coarse,
                       float level, trigger_slope slope) noexcept {
  if (!std::isfinite(coarse)) {
    return coarse;
  }
  const double sign = slope == trigger_slope::rising ? 1.0 : -1.0;
  // g(t) < 0 before the crossing, >= 0 at or after it.
  const auto g = [&](double t) {
    return sign * (static_cast<double>(interpolator.interpolate(history, t)) -
                   static_cast<double>(level));
  };

  // 1. Bracket the root between two integer positions.
  const double base = std::floor(coarse);
  double a = 0.0;
  double b = 0.0;
  double ga = 0.0;
  double gb = 0.0;
  bool bracketed = false;
  for (int widen = 0; widen < 3 && !bracketed; ++widen) {
    a = base - widen;
    b = base + 1.0 + widen;
    ga = g(a);
    gb = g(b);
    bracketed = ga < 0.0 && gb >= 0.0;
  }
  if (!bracketed) {
    return coarse;
  }

  // 2. Shrink it with false position (Illinois).
  double c = a;
  int side = 0;  // -1: last step moved a, +1: last step moved b
  for (int i = 0; i < CROSSING_MAX_ITERATIONS && b - a > CROSSING_TOLERANCE;
       ++i) {
    c = b - gb * (b - a) / (gb - ga);  // zero of the chord
    const double gc = g(c);
    if (gc < 0.0) {
      a = c;
      ga = gc;
      if (side == -1) {
        gb *= 0.5;  // b stayed put twice: pull the next chord towards it
      }
      side = -1;
    } else {
      b = c;
      gb = gc;
      if (side == +1) {
        ga *= 0.5;  // a stayed put twice
      }
      side = +1;
      if (gc == 0.0) {
        break;  // exactly on the level
      }
    }
  }
  return c;
}

}  // namespace dsp
