/* Regla única del tamaño de las FFT de los instrumentos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 5: un solo lugar para elegir el tamaño de la FFT
 * real con relleno de ceros y el de las FFT de la chirp-z (SSOT), con los
 * tamaños medidos en doc/design/analizador-metodo.md.
 */

/**
 * @file fft_size.h
 * @brief Smallest FFT sizes with only the factors 2, 3, 5 and 7.
 */

#ifndef DSP_FFT_SIZE_H
#define DSP_FFT_SIZE_H

#include <cstddef>

namespace dsp {

/**
 * @brief Smallest size >= @p at_least whose only prime factors are 2, 3, 5
 *        and 7.
 *
 * FFTW is fastest on such sizes, and they are much closer to @p at_least
 * than the next power of two (at most a few percent above it instead of up
 * to twice).  Used for the complex FFTs of the chirp-z transform.
 *
 * @return 1 for @p at_least <= 1.
 */
[[nodiscard]] std::size_t fft_size(std::size_t at_least);

/**
 * @brief As fft_size(), but even, as dsp::real_fft requires.
 *
 * Used for the zero-padded real FFT of the estimator.
 *
 * @return 2 for @p at_least <= 2.
 */
[[nodiscard]] std::size_t real_fft_size(std::size_t at_least);

}  // namespace dsp

#endif  // DSP_FFT_SIZE_H
