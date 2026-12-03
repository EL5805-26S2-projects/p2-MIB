/* Diseño de las bandas del ecualizador y su respuesta en frecuencia
 * teórica: el mismo código carga los filtros de dsp::equalizer y calcula
 * H(z) = 1 + Σ (A_b - 1) BP_b(z) en los puntos de una vista.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #35 (M3-05, NFR-14, gráfica 3 del informe). biquad y cascade
 * no permiten leer sus coeficientes, y copiar las fórmulas duplicaría el
 * diseño; Isaac eligió extraer el diseño de las bandas del ecualizador a
 * este módulo, que comparten el filtro y la teoría (SSOT).
 */

/**
 * @file equalizer_design.h
 * @brief Band design of dsp::equalizer and its theoretical response.
 */

#ifndef DSP_EQUALIZER_DESIGN_H
#define DSP_EQUALIZER_DESIGN_H

#include <array>
#include <complex>
#include <cstddef>
#include <span>

#include "dsp/equalizer.h"

namespace dsp::equalizer_design {

/// @brief Coefficients of one second-order section, in filter_bank order:
///        {b0, b1, b2, a0 = 1, a1, a2}.
using sos_row = std::array<double, 6>;

/**
 * @brief Whether band @p band filters at @p sample_rate: its centre is at
 *        most EQ_MAX_BAND_RATIO * F_s (see dsp::EQ_MAX_BAND_RATIO).
 */
[[nodiscard]] bool band_fits(std::size_t band, double sample_rate) noexcept;

/**
 * @brief The extractor of band @p band at @p sample_rate.
 *
 * RBJ band-pass with Q = EQ_BAND_Q, normalised to a monic denominator, so
 * its gain at the centre frequency is exactly 1.  A band that does not fit
 * gets the null section {0, 0, 0, 1, 0, 0}: its branch outputs zero.
 */
[[nodiscard]] sos_row band_sos(std::size_t band, double sample_rate) noexcept;

/// @brief Weight of a band's branch, A - 1 with A = 10^(gain_db / 20).
[[nodiscard]] float branch_weight(float gain_db) noexcept;

/// @brief Response of one section at the angle @p w (rad/sample).
[[nodiscard]] std::complex<double> section_response(const sos_row& sos,
                                                    double w) noexcept;

/**
 * @brief Theoretical response of the equalizer with the given band gains,
 *        H(e^{jw}) = 1 + sum_b (A_b - 1) BP_b(e^{jw}), w = 2 pi f / F_s.
 *
 * @param gains_db     Gain of each band, in dB (as get_band_gain_db()).
 * @param sample_rate  F_s, in Hz.
 * @param frequencies  Where to evaluate it, in Hz (e.g. the points of a
 *                     view).
 * @param response     Receives H at each frequency.
 * @pre response.size() == frequencies.size().  Checked with assert().
 */
void response(std::span<const float, EQ_NUM_BANDS> gains_db, double sample_rate,
              std::span<const double> frequencies,
              std::span<std::complex<double>> response);

}  // namespace dsp::equalizer_design

#endif  // DSP_EQUALIZER_DESIGN_H
