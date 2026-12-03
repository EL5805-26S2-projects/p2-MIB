/* Fase de cada punto de la vista referida al instante de disparo, a partir
 * de la DTFT de la ventana en la rejilla fina.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02, FR-14, NFR-13). Corregir solo el desfase entre el
 * inicio de la ventana y el disparo deja un error de hasta 22,5° por la
 * distancia entre el punto fino y la frecuencia real; Isaac eligió, entre
 * las estrategias medidas, referir la fase al centro de la ventana y
 * trasladarla con la frecuencia refinada (peor error medido 2°).
 */

/**
 * @file trigger_phase.h
 * @brief Phase at the trigger instant of the sinusoid behind each point.
 */

#ifndef DSP_TRIGGER_PHASE_H
#define DSP_TRIGGER_PHASE_H

#include <complex>
#include <cstddef>
#include <span>

namespace dsp {

/// @brief Where the window lies with respect to the trigger.
struct phase_reference {
  /// F_s, in Hz.
  double sample_rate = 0.0;
  /// N, samples of the window.
  std::size_t window_length = 0;
  /// Trigger position minus the index of the first sample of the window,
  /// in samples; in (-1, 0] when the window starts at the first sample
  /// after the crossing.
  double trigger_offset = 0.0;
};

/**
 * @brief Frequency of the spectral peak around fine point @p i.
 *
 * The vertex of the parabola through log|values| at the fine points i - 1,
 * i and i + 1 (unevenly spaced in general).  If @p i is at an end of the
 * grid, a neighbour is zero, or the parabola is not concave, it returns
 * frequencies[i]; the result is clamped to the neighbours' frequencies.
 *
 * @param values       Values on the fine grid.
 * @param frequencies  Their frequencies, ascending, in Hz.
 * @param i            Index of a fine point.
 * @return The refined frequency, in Hz.
 */
[[nodiscard]] double refined_frequency(
    std::span<const std::complex<float>> values,
    std::span<const double> frequencies, std::size_t i);

/// @brief @p degrees wrapped to (-180, 180].
[[nodiscard]] double wrap_degrees(double degrees);

/**
 * @brief Phase in degrees, in (-180, 180], at the trigger instant, of the
 *        fine point chosen for each cell.
 *
 * @details
 * The estimator gives, at fine point i of frequency f_i, the phase with
 * respect to the first sample of the window.  With the symmetric window
 * referred to its centre t_c = (N - 1) / 2 the window has zero phase, so
 * arg(values[i]) + w_i t_c is the phase of the sinusoid at t_c even when
 * its frequency f_0 differs from f_i.  Moving it to the trigger instant p
 * with w_i would turn that difference into an error (w_0 - w_i)(t_c - p)
 * of up to 22.5 degrees; the refined frequency makes it negligible:
 *
 *     phase = arg(values[i]) + w_i t_c - w_hat (t_c - p),  w = 2 pi f / F_s.
 *
 * For x[n] = A cos(w_0 n + phi), the phase at the trigger is that of the
 * cosine, w_0 p + phi (FR-14).  Allocates nothing.
 *
 * @par Limitation
 * The method assumes that the peak of a cell comes from one sinusoid.
 * When the window holds fewer than about two cycles of f_0, the image at
 * -f_0 overlaps the peak and biases both its phase and the refined
 * frequency.  For instance 20 Hz in a 0 to F_s/2 view (a 62 ms window,
 * 1.3 cycles) gave errors of 5 to 9 degrees.  It cannot be corrected
 * without a longer window, i.e. a finer view: the magnitude has the same
 * limitation there.
 *
 * @param values       Values on the fine grid (dsp::spectrum_estimator).
 * @param frequencies  Their frequencies, ascending, in Hz.
 * @param peaks        The fine point of each cell (dsp::cell_peaks).
 * @param reference    Window and trigger.
 * @param phases       One phase per cell, in degrees.
 * @pre phases.size() == peaks.size() and every peak < values.size() ==
 *      frequencies.size().  Checked with assert().
 */
void trigger_phases(std::span<const std::complex<float>> values,
                    std::span<const double> frequencies,
                    std::span<const std::size_t> peaks,
                    const phase_reference& reference, std::span<float> phases);

}  // namespace dsp

#endif  // DSP_TRIGGER_PHASE_H
