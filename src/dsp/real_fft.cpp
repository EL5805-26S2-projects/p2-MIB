/* Motor de FFT real: fuente única del tamaño, los búferes y los planes.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Encapsular FFTW en una sola clase compartida por OLA,
 * OLS y la convolución particionada.
 *
 * Modificación: traslado al Proyecto 2 y formato con clang-format.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Reutilizar los envoltorios RAII de FFTW de la Tarea 3 en los
 * instrumentos; se descartan fftwf_plan.cpp (copia del header),
 * fftwf_allocator.cpp (vacío) y fftw_threading_guard (sin efecto). 
 */

/**
 * @file real_fft.cpp
 * @brief Implementation of the real-input FFT engine.
 */

#include "dsp/real_fft.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace dsp {

namespace {

unsigned int fftw_flags(fft_planning planning) noexcept {
  return planning == fft_planning::measure ? FFTW_MEASURE : FFTW_ESTIMATE;
}

/// Validates N before anything is allocated.
std::size_t checked_size(std::size_t size) {
  constexpr auto max_size =
      static_cast<std::size_t>(std::numeric_limits<int>::max());
  if (size < 2 || size % 2 != 0 || size > max_size) {
    throw std::invalid_argument(
        "real_fft: the size must be even, at least 2 and fit in an int");
  }
  return size;
}

/// std::complex<float> and fftwf_complex share their layout (FFTW manual,
/// section 4.1.1), so FFTW may work directly on the complex buffer.
fftwf_complex* as_fftw(std::complex<float>* data) noexcept {
  return reinterpret_cast<fftwf_complex*>(data);
}

}  // namespace

real_fft::real_fft(std::size_t size, fft_planning planning)
    : size_(checked_size(size)),
      inverse_scale_(1.0F / static_cast<float>(size)),
      signal_(size),
      spectrum_(size / 2 + 1),
      forward_plan_(static_cast<int>(size), signal_.data(),
                    as_fftw(spectrum_.data()), fftw_flags(planning)),
      inverse_plan_(static_cast<int>(size), as_fftw(spectrum_.data()),
                    signal_.data(), fftw_flags(planning)) {
  // FFTW_MEASURE overwrites the arrays while planning, so the buffers are
  // cleared afterwards: no caller ever reads uninitialized memory.
  std::ranges::fill(signal(), 0.0F);
  std::ranges::fill(spectrum(), complex_type{});
}

std::span<float> real_fft::signal() noexcept {
  return {signal_.data(), size_};
}

std::span<const float> real_fft::signal() const noexcept {
  return {signal_.data(), size_};
}

std::span<real_fft::complex_type> real_fft::spectrum() noexcept {
  return {spectrum_.data(), bins()};
}

std::span<const real_fft::complex_type> real_fft::spectrum() const noexcept {
  return {spectrum_.data(), bins()};
}

void real_fft::forward() noexcept {
  forward_plan_.execute();
}

void real_fft::inverse() noexcept {
  inverse_plan_.execute();
  for (float& sample : signal()) {
    sample *= inverse_scale_;
  }
}

void real_fft::spectrum_of(std::span<const float> x,
                           std::span<complex_type> out) {
  if (x.size() > size_ || out.size() != bins()) {
    throw std::invalid_argument("real_fft::spectrum_of: wrong sizes");
  }
  const std::span<float> time = signal();
  std::ranges::copy(x, time.begin());
  std::ranges::fill(time.subspan(x.size()), 0.0F);
  forward();
  std::ranges::copy(spectrum(), out.begin());
}

}  // namespace dsp