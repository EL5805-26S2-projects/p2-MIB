/* Política de tiempo del analizador de espectro: resolución objetivo,
 * duración y largo de la ventana, y avance entre cuadros, derivados de la
 * vista y de F_s.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 2. Las reglas se eligieron en M2-01
 * (doc/design/analizador-metodo.md); que vivan junto al analizador y se
 * entreguen juntas en una sola función lo eligió Isaac a partir de
 * alternativas presentadas.
 *
 * Modificación: largo del historial que necesita el analizador.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26, decisión 1: que el analizador dimensione su historial
 * con las mismas reglas que la ventana y el avance (SSOT).
 *
 * Modificación: ventana y avance de la respuesta H.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03, NFR-14): con la ventana de una vista ancha
 * (62,5 ms) un retardo de 10 ms baja |H| 2 dB; Isaac eligió una ventana
 * mínima de 0,5 s y un promedio de unos 2 s, a partir de las mediciones
 * presentadas (con 0,25 s la fase de H quedaba al borde de los 5°).
 */

/**
 * @file spectrum_analyzer_policy.h
 * @brief Window and hop of the spectrum analyzer for a view.
 */

#ifndef INSTRUMENTS_SPECTRUM_ANALYZER_POLICY_H
#define INSTRUMENTS_SPECTRUM_ANALYZER_POLICY_H

#include <cstddef>

#include "dsp/frequency_grid.h"

namespace instruments::spectrum_analyzer_policy {

/// @brief Lower bound of the resolution target, in Hz (NFR-9).
inline constexpr double MIN_RESOLUTION_HZ = 2.0;
/// @brief The resolution target is this many local spacings (NFR-9).
inline constexpr double SPACINGS_PER_RESOLUTION = 4.0;
/// @brief Shortest window, in s: keeps the image at -f below the
///        tolerance of NFR-10 at 20 Hz (M2-01).
inline constexpr double MIN_WINDOW_SECONDS = 0.0625;
/// @brief Longest hop between frames, in s (NFR-16 asks for 0.1 s).
inline constexpr double MAX_HOP_SECONDS = 0.05;
/// @brief Fewest frames per window length (M2-01).
inline constexpr double HOPS_PER_WINDOW = 4.0;
/// @brief Shortest window of the response H, in s.  A delay of 10 ms in
///        the path (NFR-14) misaligns the windows of A and B: |H| drops
///        2 dB with a 62.5 ms window, 0.12 dB with 0.25 s and 0.03 dB
///        with 0.5 s, and the part of B outside the window of A adds an
///        error to the phase (worst 5.1 degrees with 0.25 s, 3.1 with
///        0.5 s, over the cases of test_spectrum_response.cpp).
inline constexpr double MIN_RESPONSE_WINDOW_SECONDS = 0.5;
/// @brief Memory of the average of the response H, in s: it converges
///        well before the 5 s of NFR-14 and follows a change of the path
///        in about that time.
inline constexpr double RESPONSE_MEMORY_SECONDS = 2.0;

/**
 * @brief How the analyzer covers the signal in time for one view.
 * Every field derives from the same window, so they never disagree.
 */
struct timing {
  /// ΔFr = max(SPACINGS_PER_RESOLUTION δ_min, MIN_RESOLUTION_HZ), in Hz,
  /// with δ_min the smallest local spacing of the view.
  double resolution;
  /// N = round(T F_s), with T = max(c / ΔFr, MIN_WINDOW_SECONDS) and c =
  /// dsp::analysis_window::RESOLUTION_FACTOR; at least
  /// dsp::analysis_window::MIN_LENGTH.
  std::size_t window_length;
  /// N / F_s, in s: the window actually used.
  double window_seconds;
  /// round(hop F_s), hop = min(MAX_HOP_SECONDS, window_seconds /
  /// HOPS_PER_WINDOW); at least 1.
  std::size_t hop_length;
  /// hop_length / F_s, in s: the hop actually used.
  double hop_seconds;
};

/**
 * @brief The timing of the analyzer for the view of @p grid at its F_s.
 *
 * DESIGN LORE: The resolution target uses the smallest spacing of the
 * whole view, so one window serves every pair of tones that NFR-9 may
 * place in it (M2-01).  The rules are those of
 * scripts/analizador/prototipo.py (resolution_target, window_length,
 * hop_seconds), whose results back NFR-9 to NFR-16.
 */
[[nodiscard]] timing timing_for(const dsp::frequency_grid& grid);

/**
 * @brief The timing of the response H for the view of @p grid: the window
 *        of timing_for(), at least MIN_RESPONSE_WINDOW_SECONDS long, and
 *        its hop by the same rule.
 *
 * H needs no finer resolution than the view, but a longer window than a
 * wide view uses, because the path delays B with respect to A.
 */
[[nodiscard]] timing response_timing_for(const dsp::frequency_grid& grid);

/**
 * @brief Samples of each channel the analyzer must keep at @p sample_rate:
 *        the longest window any view can need plus the longest hop.
 *
 * With that much history, the window of any view ending at the newest hop
 * boundary is always available.
 */
[[nodiscard]] std::size_t history_length(double sample_rate);

}  // namespace instruments::spectrum_analyzer_policy

#endif  // INSTRUMENTS_SPECTRUM_ANALYZER_POLICY_H
