/* Transformada chirp-z (algoritmo de Bluestein) sobre FFTW: la DTFT de N
 * muestras reales en M frecuencias equiespaciadas de cualquier tramo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 1: la chirp-z como clase genérica propia, que el
 * estimador usa en las celdas más angostas que un bin (método híbrido de
 * M2-01, doc/design/analizador-metodo.md).
 */

/**
 * @file chirp_z.h
 * @brief Chirp-z transform of a real block on an arbitrary uniform grid.
 */

#ifndef DSP_CHIRP_Z_H
#define DSP_CHIRP_Z_H

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

#include "dsp/fftwf_allocator.h"
#include "dsp/fftwf_plan.h"

namespace dsp {

/**
 * @class chirp_z
 * @brief DTFT of N real samples at M equally spaced frequencies.
 *
 * @details
 * compute() returns, for k = 0 ... M-1,
 *
 *     X[k] = sum_{n=0}^{N-1} x[n] exp(-j 2 pi (f0 + k df) n),
 *
 * with f0 and df in cycles per sample, so the object does not depend on
 * the sampling rate.  It uses Bluestein's identity
 * kn = (k^2 + n^2 - (k - n)^2) / 2, which turns the sum into a linear
 * convolution with a chirp, computed with two FFTs of size
 * L = fft_size(N + M - 1):
 *
 * 1. a[n] = x[n] exp(-j 2 pi f0 n) exp(-j pi df n^2), zero padded to L;
 * 2. y = IFFT(FFT(a) * B), where B is the precomputed FFT of the chirp
 *    b[m] = exp(+j pi df m^2), m = -(N-1) ... M-1, scaled by 1/L;
 * 3. X[k] = exp(-j pi df k^2) y[k].
 *
 * DESIGN LORE: Everything that does not depend on the samples (both
 * chirps, B and the FFTW plans, planned with FFTW_ESTIMATE as decided in
 * #25) is built in the constructor, outside the audio thread and outside
 * render().  compute() only multiplies and runs two FFTs, and never
 * allocates.  The phases of the chirps are computed in double and reduced
 * modulo one cycle before rounding to float, because n^2 df grows to tens
 * of thousands of cycles for the windows of the analyzer.  The object
 * can be moved but not copied, like dsp::real_fft: the plans point to the
 * heap memory of the buffers, which a move does not touch.
 */
class chirp_z {
 public:
  using complex_type = std::complex<float>;

  /**
   * @param input_length  N, samples per block; at least 1.
   * @param points        M, output frequencies; at least 1.
   * @param start         f0, first frequency, in cycles per sample.
   * @param step          df, spacing between frequencies, in cycles per
   *                      sample.
   * @throws std::invalid_argument if @p input_length or @p points is 0.
   * @throws std::bad_alloc or std::runtime_error if FFTW fails.
   */
  chirp_z(std::size_t input_length, std::size_t points, double start,
          double step);

  chirp_z(chirp_z&&) noexcept = default;
  chirp_z& operator=(chirp_z&&) noexcept = default;
  chirp_z(const chirp_z&) = delete;
  chirp_z& operator=(const chirp_z&) = delete;
  ~chirp_z() = default;

  /// @brief N, samples per block.
  [[nodiscard]] std::size_t input_length() const {
    return chirp_in_.size();
  }
  /// @brief M, output frequencies.
  [[nodiscard]] std::size_t points() const {
    return chirp_out_.size();
  }
  /// @brief L, size of the FFTs.
  [[nodiscard]] std::size_t fft_length() const {
    return work_.size();
  }

  /**
   * @brief out[k] = X[k] for the block @p x.
   * @pre x.size() == input_length(), out.size() == points().  Checked with
   *      assert().
   */
  void compute(std::span<const float> x, std::span<complex_type> out);

 private:
  std::vector<complex_type> chirp_in_;   ///< exp(-j2pi f0 n - j pi df n^2)
  std::vector<complex_type> chirp_out_;  ///< exp(-j pi df k^2)
  std::vector<complex_type> kernel_;     ///< B = FFT(b) / L
  // DESIGN LORE: The buffer is declared before the plans, so it is built
  // first (the plans need its address) and destroyed last.
  fftwf_aligned_buffer<fftwf_complex> work_;
  fftwf_forward_plan forward_;
  fftwf_inverse_plan inverse_;
};

}  // namespace dsp

#endif  // DSP_CHIRP_Z_H
