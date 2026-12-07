/* Promedio móvil de longitud ajustable con suma acumulada: filtro FIR de
 * fase lineal cuyo retardo exacto es (M - 1) / 2 muestras.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Reducir el ruido de la señal con la que se detecta el disparo
 * sin sesgar el instante del cruce, porque el retardo de un FIR simétrico
 * se conoce y se compensa (NFR-7, M1-02).
 */

/**
 * @file moving_average.h
 * @brief Moving-average (boxcar) low-pass filter of adjustable length.
 */

#ifndef DSP_MOVING_AVERAGE_H
#define DSP_MOVING_AVERAGE_H

#include <cstddef>
#include <vector>

namespace dsp {

/**
 * @class moving_average
 * @brief y[n] = (x[n] + x[n-1] + ... + x[n-M+1]) / M, computed in O(1)
 *        per sample.
 *
 * @details
 * The moving average is an FIR filter with M equal coefficients 1/M.
 * Being symmetric, it has linear phase: every frequency is delayed by
 * exactly (M - 1) / 2 samples, so y[n] describes the input around the
 * instant n - (M - 1) / 2 (see delay()).  A crossing found on y can be
 * moved back by that delay to get the instant on x without any bias.
 *
 * It averages M samples, so white noise loses a factor sqrt(M) of its
 * standard deviation, while a sine of period T samples keeps the gain
 *
 *   G = sin(pi M / T) / (M sin(pi / T)),
 *
 * close to 1 when M is small compared with T (for M = T / 40,
 * G = 0.999).
 *
 * The first M - 1 outputs after reset() or a change of length are not
 * valid (the window is not full yet): push() reports it.  Not thread
 * safe; no allocation outside reserve().
 */
class moving_average {
 public:
  /**
   * @brief Allocates room for lengths up to @p max_length and sets the
   *        length to 1 (no filtering).
   * @param max_length  Largest length set_length() will accept; 0 is
   *                    taken as 1.
   * @warning Allocates: call it from prepare().
   */
  void reserve(std::size_t max_length);

  /**
   * @brief Changes the length M and restarts the filter.
   * @param length  New length, clamped to [1, max_length()].
   */
  void set_length(std::size_t length) noexcept;

  /// @brief Forgets the samples; the next M - 1 outputs are not valid.
  void reset() noexcept;

  /**
   * @brief Adds one sample.
   * @param x  The new input sample.
   * @return True if the window is full, so value() is a valid output.
   */
  bool push(float x) noexcept;

  /// @brief Last output: the mean of the last length() samples.
  [[nodiscard]] float value() const noexcept {
    return static_cast<float>(sum_ / static_cast<double>(length_));
  }

  /// @brief Current length M.
  [[nodiscard]] std::size_t length() const noexcept {
    return length_;
  }

  /// @brief Largest length accepted.
  [[nodiscard]] std::size_t max_length() const noexcept {
    return window_.size();
  }

  /// @brief Group delay (M - 1) / 2, in samples.
  [[nodiscard]] double delay() const noexcept {
    return (static_cast<double>(length_) - 1.0) / 2.0;
  }

 private:
  /// Last samples, as a ring of max_length() slots (only length_ used).
  std::vector<float> window_;
  /// Current length M.
  std::size_t length_ = 1;
  /// Slot the next sample goes to.
  std::size_t next_ = 0;
  /// Samples in the window since the last reset, up to length_.
  std::size_t filled_ = 0;
  /// Sum of the samples in the window, in double to avoid drift.
  double sum_ = 0.0;
};

}  // namespace dsp

#endif  // DSP_MOVING_AVERAGE_H
