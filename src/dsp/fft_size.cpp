/* Regla única del tamaño de las FFT de los instrumentos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 5, ver include/dsp/fft_size.h.
 */

/**
 * @file fft_size.cpp
 * @brief Implementation of dsp::fft_size() and dsp::real_fft_size().
 */

#include "dsp/fft_size.h"

#include <initializer_list>

namespace dsp {

namespace {

/// True when @p n has no prime factor other than 2, 3, 5 and 7.
bool is_seven_smooth(std::size_t n) {
  for (const std::size_t f : {2u, 3u, 5u, 7u}) {
    while (n % f == 0) {
      n /= f;
    }
  }
  return n == 1;
}

/// Smallest seven-smooth size >= @p at_least that is a multiple of @p step.
std::size_t smallest_smooth(std::size_t at_least, std::size_t step) {
  std::size_t n = at_least < step ? step : at_least;
  n += (step - n % step) % step;
  while (!is_seven_smooth(n)) {
    n += step;
  }
  return n;
}

}  // namespace

std::size_t fft_size(std::size_t at_least) {
  return smallest_smooth(at_least, 1);
}

std::size_t real_fft_size(std::size_t at_least) {
  return smallest_smooth(at_least, 2);
}

}  // namespace dsp
