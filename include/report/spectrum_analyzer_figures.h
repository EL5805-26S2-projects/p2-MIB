/* Datos de las gráficas 1 a 3 del informe, calculados con cuadros del
 * analizador de espectro del grupo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54 y #55 (M6, sección 4.1 del enunciado). Las gráficas
 * deben construirse con cuadros de nuestros instrumentos; Isaac eligió
 * funciones puras, sin E/S, que crean el analizador con la factory como
 * el arnés de evaluación y miden igual que las pruebas de aceptación, para
 * poder probarlas y regenerar los datos con tools/informe_graficas_analizador.cpp.
 */

/**
 * @file spectrum_analyzer_figures.h
 * @brief Data of graphs 1 to 3 of the report, from analyzer frames.
 */

#ifndef REPORT_SPECTRUM_ANALYZER_FIGURES_H
#define REPORT_SPECTRUM_ANALYZER_FIGURES_H

#include <cstddef>
#include <span>
#include <vector>

#include "dsp/equalizer.h"
#include "instruments/spectrum_analyzer.h"

namespace report {

/// @brief A frequency view of the analyzer at a sampling rate; every field
///        is set by the caller.
struct figure_view {
  double sample_rate = 0.0;
  std::size_t width = 0;  ///< P, points of the axis.
  double low_frequency = 0.0;
  double high_frequency = 0.0;
  instruments::frequency_axis axis = instruments::frequency_axis::linear;
};

/// @brief One point of a frame: frequency and magnitude in dB.
struct spectrum_row {
  double frequency = 0.0;
  double magnitude_db = 0.0;
};

/**
 * @brief Graph 1 (NFR-9): the frame of two equal sinusoids ΔFr apart.
 *
 * The first tone sits ΔFr/2 below the centre of the view and the second
 * one ΔFr above it, with ΔFr = max(4 δ, 2 Hz) and δ the local spacing of
 * the axis, as in the acceptance test.  The dip is measured as there: the
 * maxima within one point of each tone and the lowest point between them.
 */
struct tone_pair_figure {
  double resolution_hz = 0.0;  ///< ΔFr.
  double first_hz = 0.0;       ///< Frequency of the lower tone.
  double second_hz = 0.0;      ///< Frequency of the upper tone.
  double dip_db = 0.0;         ///< Drop below the smaller maximum.
  double zoom_low = 0.0;       ///< Suggested plot range, inside the view.
  double zoom_high = 0.0;
  std::vector<spectrum_row> rows;  ///< The whole frame, P rows.
};

/// @brief Amplitude of each tone of graph 1, in FS.
inline constexpr double TONE_PAIR_AMPLITUDE = 0.3;

/// @brief Graph 1 for @p view; the axis must be linear.
[[nodiscard]] tone_pair_figure tone_pair(const figure_view& view);

/// @brief One tone of the sweep of graph 2 and its amplitude error.
struct amplitude_row {
  double frequency = 0.0;
  double error_db = 0.0;
};

/**
 * @brief Graph 2 (NFR-10): the error of the shown amplitude while a
 *        sinusoid sweeps @p intervals consecutive intervals of the axis.
 */
struct amplitude_sweep_figure {
  std::vector<double> axis_points;  ///< The points the sweep crosses.
  std::vector<amplitude_row> rows;  ///< One row per tone, ascending.
};

/// @brief Amplitude of the tone of graph 2, in FS.
inline constexpr double SWEEP_AMPLITUDE = 0.5;

/**
 * @brief Error, in dB, of the largest magnitude within 2 ΔFr of @p f for a
 *        single sinusoid of amplitude @p amplitude, with a fresh analyzer.
 */
[[nodiscard]] double amplitude_error_db(const figure_view& view, double f,
                                        double amplitude);

/**
 * @brief Graph 2: from axis point @p first_point, @p intervals intervals of
 *        the axis in @p steps steps each (intervals * steps + 1 tones).
 */
[[nodiscard]] amplitude_sweep_figure amplitude_sweep(const figure_view& view,
                                                     std::size_t first_point,
                                                     std::size_t intervals,
                                                     std::size_t steps);

/// @brief One point of graph 3: H measured and calculated.
struct response_row {
  double frequency = 0.0;
  double measured_db = 0.0;
  double measured_degrees = 0.0;
  double theory_db = 0.0;
  double theory_degrees = 0.0;
};

/// @brief Band gains of the equalizer, in dB.
using band_gains = std::span<const float, dsp::EQ_NUM_BANDS>;

/// @brief Standard deviation of the white noise of graph 3, in FS.
inline constexpr float NOISE_DEVIATION = 0.05F;

/**
 * @brief Graph 3: H of the analyzer, measured with @p seconds of white
 *        noise through dsp::equalizer with @p gains, next to the response
 *        that dsp::equalizer_design calculates from its coefficients.
 */
[[nodiscard]] std::vector<response_row> equalizer_response(
    const figure_view& view, band_gains gains, double seconds, unsigned seed);

}  // namespace report

#endif  // REPORT_SPECTRUM_ANALYZER_FIGURES_H
