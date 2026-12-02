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
 * @file moving_average.cpp
 * @brief Implementation of the moving average.
 *
 * @details
 * The running sum avoids adding M samples for every output: when a new
 * sample x[n] enters the window, the one that falls out, x[n - M], is
 * subtracted:
 *
 *   S[n] = S[n-1] + x[n] - x[n-M],      y[n] = S[n] / M
 *
 * so each output costs one addition, one subtraction and one division,
 * whatever M is.  The ring keeps the last M samples to know which one
 * falls out.
 */

#include "dsp/moving_average.h"

#include <algorithm>

namespace dsp {

/**
 * @brief Allocates the ring and restarts with M = 1.
 * @param max_length  Largest length to support (0 becomes 1).
 */
void moving_average::reserve(std::size_t max_length) {
  window_.assign(std::max<std::size_t>(max_length, 1), 0.0f);
  length_ = 1;
  reset();
}

/**
 * @brief Changes M and restarts.
 *
 * @details
 * The old sum mixes samples of a different window length, so it cannot be
 * reused: the filter restarts and needs M new samples before its output
 * is valid again.
 *
 * @param length  New length, clamped to [1, max_length()].
 */
void moving_average::set_length(std::size_t length) noexcept {
  length_ = std::clamp<std::size_t>(length, 1,
                                    std::max<std::size_t>(window_.size(), 1));
  reset();
}

/**
 * @brief Empties the window.
 */
void moving_average::reset() noexcept {
  next_ = 0;
  filled_ = 0;
  sum_ = 0.0;
}

/**
 * @brief Adds one sample to the running sum.
 *
 * @details
 * Uses only the first length_ slots of the ring.  While the window is not
 * full, the sample is only added; once it is full, the sample stored in
 * the slot about to be overwritten is x[n - M] and is subtracted.
 *
 * @param x  The new sample.
 * @return True once the window holds M samples.
 */
bool moving_average::push(float x) noexcept {
  if (window_.empty()) {
    sum_ = x;  // never reserved: behaves as M = 1
    return true;
  }
  if (filled_ == length_) {
    sum_ -= window_[next_];  // x[n - M] leaves the window
  } else {
    ++filled_;
  }
  window_[next_] = x;
  sum_ += x;
  next_ = (next_ + 1) % length_;
  return filled_ == length_;
}

}  // namespace dsp
