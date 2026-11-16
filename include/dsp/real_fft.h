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
 * @file real_fft.h
 * @brief Real-input FFT engine shared by every convolution method.
 */

#ifndef DSP_REAL_FFT_H
#define DSP_REAL_FFT_H

#include <complex>
#include <cstddef>
#include <span>

#include "dsp/fftwf_allocator.h"
#include "dsp/fftwf_plan.h"

namespace dsp {

/// How much time FFTW may spend choosing the algorithm of the plans.
enum class fft_planning {
  estimate,  ///< Instant setup, reasonable speed.
  measure    ///< Slower setup (it times candidates), faster execution.
};

/**
 * @class real_fft
 * @brief Owns one FFT size N, its aligned buffers and its two plans.
 *
 * @details
 * This is the single source of truth of the transform: its size N and
 * the layout of its data, N real samples in the time domain and
 * N/2 + 1 complex bins in the frequency domain.  The convolution methods
 * only see two spans and two operations, never FFTW itself:
 *
 * 1. write the samples into signal(),
 * 2. forward(): spectrum() = DFT of signal(),
 * 3. work on spectrum() (e.g. multiply by H[k]),
 * 4. inverse(): signal() = inverse DFT of spectrum(), already scaled by
 *    1/N, after which spectrum() holds garbage.
 *
 * Building or destroying an object creates or destroys FFTW plans, so it
 * must happen outside the audio thread.  forward(), inverse() and the
 * accessors allocate nothing and may run on the audio thread.
 *
 * Objects can be moved but not copied.  Moving is safe because the plans
 * point to the heap memory of the buffers, which a move does not touch.
 */
class real_fft {
 public:
  using complex_type = std::complex<float>;

  /**
   * @param size      Transform size N; even and at least 2.  A power of
   *                  two makes FFTW fastest.
   * @param planning  Planning effort for FFTW.
   * @throws std::invalid_argument if @p size is not valid.
   * @throws std::bad_alloc or std::runtime_error if FFTW fails.
   */
  explicit real_fft(std::size_t size,
                    fft_planning planning = fft_planning::estimate);

  real_fft(real_fft&&) noexcept = default;
  real_fft& operator=(real_fft&&) noexcept = default;
  real_fft(const real_fft&) = delete;
  real_fft& operator=(const real_fft&) = delete;
  ~real_fft() = default;

  /// Transform size N.
  [[nodiscard]] std::size_t size() const noexcept {
    return size_;
  }

  /// Number of complex bins of the spectrum, N/2 + 1.
  [[nodiscard]] std::size_t bins() const noexcept {
    return size_ / 2 + 1;
  }

  /// Time-domain buffer of N samples.
  [[nodiscard]] std::span<float> signal() noexcept;
  [[nodiscard]] std::span<const float> signal() const noexcept;

  /// Frequency-domain buffer of N/2 + 1 bins.
  [[nodiscard]] std::span<complex_type> spectrum() noexcept;
  [[nodiscard]] std::span<const complex_type> spectrum() const noexcept;

  /// spectrum() = DFT of signal().  RT safe.
  void forward() noexcept;

  /// signal() = inverse DFT of spectrum(), scaled by 1/N.  Overwrites
  /// spectrum().  RT safe.
  void inverse() noexcept;

  /**
   * @brief Computes the N/2 + 1 bins of @p x, zero padded to N samples.
   *
   * Meant for preparing a FIR spectrum outside the audio thread.  It
   * uses (and overwrites) signal() and spectrum().
   *
   * @throws std::invalid_argument if @p x is longer than N or
   *         @p out does not have bins() elements.
   */
  void spectrum_of(std::span<const float> x, std::span<complex_type> out);

 private:
  std::size_t size_;
  float inverse_scale_;  ///< 1/N, since FFTW's inverse is unnormalized.
  // DESIGN LORE: The buffers are declared before the plans, so they are
  // built first (the plans need their addresses) and destroyed last.
  fftwf_aligned_buffer<float> signal_;
  fftwf_aligned_buffer<complex_type> spectrum_;
  fftwf_r2c_plan forward_plan_;
  fftwf_c2r_plan inverse_plan_;
};

}  // namespace dsp

#endif  // DSP_REAL_FFT_H