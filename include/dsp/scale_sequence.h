/* Secuencia de escalas 1-2-5 entre dos límites, con búsqueda del valor más
 * cercano, del menor que alcanza un valor y de los vecinos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Las escalas del osciloscopio siguen exactamente la secuencia
 * 1-2-5 (FR-5); la autoescala elige en ella (M1-06), los controles de la
 * GUI la recorren (M1-08) y el analizador la usa para los dB/div (M2-07).
 */

/**
 * @file scale_sequence.h
 * @brief The 1-2-5 sequence of instrument scales.
 */

#ifndef DSP_SCALE_SEQUENCE_H
#define DSP_SCALE_SEQUENCE_H

#include <cstddef>
#include <span>
#include <vector>

namespace dsp {

/**
 * @class scale_sequence
 * @brief All values m * 10^e with m in {1, 2, 5} between two limits, in
 *        increasing order.
 *
 * @details
 * Instruments use the 1-2-5 sequence because its steps are almost equal
 * on a logarithmic scale (x2, x2.5, x2): each step changes the size of
 * the trace by about the same factor.  For instance, from 10 us/div to
 * 1 s/div:
 *
 *   10, 20, 50 us; 100, 200, 500 us; 1, 2, 5 ms; ...; 100, 200, 500 ms; 1 s
 *
 * Exactness: a value 10^e with e < 0 cannot be stored exactly in binary,
 * so the values are computed as m / 10^(-e), dividing by an exact integer
 * power of ten.  IEEE division rounds correctly, so each value is the
 * double nearest to the decimal number: 5e-3 in the sequence is equal (==)
 * to the literal 0.005.  That makes "is this exactly a 1-2-5 value?"
 * checks reliable.
 *
 * "Nearest" is measured on a logarithmic scale (by ratio, not by
 * difference): 3 is nearer to 2 (ratio 1.5) than to 5 (ratio 1.67).
 *
 * The values are computed in the constructor (allocates); queries do not
 * allocate.
 */
class scale_sequence {
 public:
  /**
   * @brief Builds the sequence between @p minimum and @p maximum
   *        (included if they are 1-2-5 values).
   * @param minimum  Smallest value; positive.
   * @param maximum  Largest value; not below @p minimum.
   * @throws std::invalid_argument if the limits are not finite and
   *         positive, are reversed, or leave no 1-2-5 value between them.
   */
  scale_sequence(double minimum, double maximum);

  /// @brief Every value, increasing.
  [[nodiscard]] std::span<const double> values() const noexcept {
    return values_;
  }

  /// @brief Number of values.
  [[nodiscard]] std::size_t size() const noexcept {
    return values_.size();
  }

  /// @brief Value at position @p i (clamped to the last one).
  [[nodiscard]] double at(std::size_t i) const noexcept;

  /// @brief Smallest value.
  [[nodiscard]] double front() const noexcept {
    return values_.front();
  }

  /// @brief Largest value.
  [[nodiscard]] double back() const noexcept {
    return values_.back();
  }

  /**
   * @brief Position of the value nearest to @p x on a logarithmic scale.
   * @param x  Any value; non-positive or non-finite gives position 0.
   * @return Index in [0, size()).
   */
  [[nodiscard]] std::size_t nearest_index(double x) const noexcept;

  /**
   * @brief Position of the smallest value that is >= @p x.
   * @param x  Any value.
   * @return Index; the last one if every value is below @p x.
   */
  [[nodiscard]] std::size_t index_at_least(double x) const noexcept;

  /**
   * @brief Position of the largest value that is <= @p x.
   * @param x  Any value.
   * @return Index; 0 if every value is above @p x.
   */
  [[nodiscard]] std::size_t index_at_most(double x) const noexcept;

  /// @brief Value nearest to @p x (see nearest_index()).
  [[nodiscard]] double nearest(double x) const noexcept {
    return values_[nearest_index(x)];
  }

  /// @brief Next larger value after the one nearest to @p x (or the same
  ///        at the end): the "+" button of a scale control.
  [[nodiscard]] double next(double x) const noexcept;

  /// @brief Next smaller value before the one nearest to @p x (or the
  ///        same at the start): the "-" button of a scale control.
  [[nodiscard]] double previous(double x) const noexcept;

  /**
   * @brief Whether @p x is exactly one of the values.
   * @param x  Value to check.
   * @return True if some value is == @p x.
   */
  [[nodiscard]] bool contains(double x) const noexcept;

 private:
  /// The values, increasing.
  std::vector<double> values_;
};

}  // namespace dsp

#endif  // DSP_SCALE_SEQUENCE_H
