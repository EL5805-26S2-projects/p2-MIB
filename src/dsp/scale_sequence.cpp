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
 * @file scale_sequence.cpp
 * @brief Construction and queries of the 1-2-5 sequence.
 */

#include "dsp/scale_sequence.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dsp {

namespace {

/// Relative slack when comparing with the limits, so that a limit given
/// as 1e-5 still includes the sequence's own 1e-5 despite rounding.
constexpr double LIMIT_SLACK = 1e-9;

/**
 * @brief m * 10^e, computed so that it is the double nearest to the
 *        decimal value.
 *
 * @details
 * 10^k for k >= 0 is an exact integer in double (up to 10^22), so
 * m * 10^k is exact; for e < 0 the value is m / 10^(-e), one correctly
 * rounded division of exact numbers.  Computing m * 10^e with a negative
 * e would multiply by an already rounded 10^e and could be off by one
 * unit in the last place.
 *
 * @param mantissa  1, 2 or 5.
 * @param exponent  Decimal exponent e.
 * @return The value.
 */
double decimal_value(int mantissa, int exponent) noexcept {
  double power = 1.0;  // 10^|e|, built by exact multiplications
  for (int k = 0; k < std::abs(exponent); ++k) {
    power *= 10.0;
  }
  return exponent >= 0 ? mantissa * power : mantissa / power;
}

}  // namespace

/**
 * @brief Generates every 1-2-5 value between the limits.
 *
 * @details
 * The decades go from floor(log10(min)) to floor(log10(max)), one more on
 * each side because log10 of a rounded limit such as 1e-5 may land just
 * below or above the integer; in each decade the candidates 1, 2 and 5
 * times 10^e are kept if they lie in [min, max], with a relative slack of
 * 1e-9 for rounding.  Example:
 * [1e-3, 1] gives 1, 2, 5 mFS; 10, 20, 50 mFS; 100, 200, 500 mFS; 1 FS
 * (10 values).
 *
 * @param minimum  Smallest value.
 * @param maximum  Largest value.
 * @throws std::invalid_argument on invalid limits or an empty sequence.
 */
scale_sequence::scale_sequence(double minimum, double maximum) {
  if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum <= 0.0 ||
      maximum < minimum) {
    throw std::invalid_argument("scale_sequence: invalid limits");
  }
  const double low = minimum * (1.0 - LIMIT_SLACK);
  const double high = maximum * (1.0 + LIMIT_SLACK);
  const int first = static_cast<int>(std::floor(std::log10(minimum))) - 1;
  const int last = static_cast<int>(std::floor(std::log10(maximum))) + 1;
  for (int e = first; e <= last; ++e) {
    for (const int m : {1, 2, 5}) {
      const double v = decimal_value(m, e);
      if (v >= low && v <= high) {
        values_.push_back(v);
      }
    }
  }
  if (values_.empty()) {
    throw std::invalid_argument("scale_sequence: no 1-2-5 value in range");
  }
}

/**
 * @brief Value at a position, clamped.
 * @param i  Position.
 * @return values()[min(i, size() - 1)].
 */
double scale_sequence::at(std::size_t i) const noexcept {
  return values_[std::min(i, values_.size() - 1)];
}

/**
 * @brief Nearest value by ratio.
 *
 * @details
 * The distance between x and a value v is |log(x / v)|: the factor that
 * separates them, whatever the decade.  The sequence is sorted, so the
 * nearest is either the smallest value >= x or the one before it; only
 * those two are compared.  On a tie (x exactly in the geometric middle)
 * the smaller value wins.
 *
 * @param x  Any value.
 * @return Index of the nearest value.
 */
std::size_t scale_sequence::nearest_index(double x) const noexcept {
  if (!std::isfinite(x) || x <= 0.0) {
    return 0;
  }
  const std::size_t above = index_at_least(x);
  if (above == 0 || values_[above] < x) {
    return above;  // x below the first value, or above the last one
  }
  const std::size_t below = above - 1;
  const double up = std::log(values_[above] / x);
  const double down = std::log(x / values_[below]);
  return up < down ? above : below;
}

/**
 * @brief Smallest value >= x.
 *
 * @details
 * std::lower_bound does a binary search on the sorted values and returns
 * the first one that is not less than x.  If none is, the last index is
 * returned (the largest scale available).
 *
 * @param x  Any value.
 * @return Its index.
 */
std::size_t scale_sequence::index_at_least(double x) const noexcept {
  const auto it = std::lower_bound(values_.begin(), values_.end(), x);
  if (it == values_.end()) {
    return values_.size() - 1;
  }
  return static_cast<std::size_t>(it - values_.begin());
}

/**
 * @brief Largest value <= x.
 *
 * @details
 * std::upper_bound returns the first value greater than x; the one before
 * it is the largest <= x.  If every value is greater, index 0 is returned.
 *
 * @param x  Any value.
 * @return Its index.
 */
std::size_t scale_sequence::index_at_most(double x) const noexcept {
  const auto it = std::upper_bound(values_.begin(), values_.end(), x);
  if (it == values_.begin()) {
    return 0;
  }
  return static_cast<std::size_t>(it - values_.begin()) - 1;
}

/**
 * @brief One step up from the value nearest to x.
 * @param x  Current scale.
 * @return The next value, or the last one.
 */
double scale_sequence::next(double x) const noexcept {
  return at(nearest_index(x) + 1);
}

/**
 * @brief One step down from the value nearest to x.
 * @param x  Current scale.
 * @return The previous value, or the first one.
 */
double scale_sequence::previous(double x) const noexcept {
  const std::size_t i = nearest_index(x);
  return values_[i == 0 ? 0 : i - 1];
}

/**
 * @brief Exact membership.
 *
 * @details
 * Since every value is the double nearest to its decimal number, a scale
 * written as a literal (0.005) or obtained from at() compares equal.
 *
 * @param x  Value to check.
 * @return True if x is one of the values.
 */
bool scale_sequence::contains(double x) const noexcept {
  return std::binary_search(values_.begin(), values_.end(), x);
}

}  // namespace dsp
