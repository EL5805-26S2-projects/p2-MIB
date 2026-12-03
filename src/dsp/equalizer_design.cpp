/* Diseño de las bandas del ecualizador y su respuesta teórica.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #35 (M3-05), ver include/dsp/equalizer_design.h.  Las
 * fórmulas de band_sos(), band_fits() y branch_weight() se trasladaron sin
 * cambios desde src/dsp/equalizer.cpp (Mariano Mora y José Barquero).
 */

/**
 * @file equalizer_design.cpp
 * @brief Implementation of dsp::equalizer_design.
 */

#include "dsp/equalizer_design.h"

#include <cassert>
#include <cmath>
#include <numbers>

namespace dsp::equalizer_design {

bool band_fits(std::size_t band, double sample_rate) noexcept {
  return band < EQ_NUM_BANDS && sample_rate > 0.0 &&
         static_cast<double>(EQ_BAND_FREQUENCY_HZ[band]) <=
             static_cast<double>(EQ_MAX_BAND_RATIO) * sample_rate;
}

/**
 * @details
 * RBJ cookbook band-pass, constant 0 dB peak gain:
 *
 *     alpha = sin(w0) / (2 Q),  w0 = 2 pi f0 / F_s,
 *     b = [alpha, 0, -alpha] / (1 + alpha),
 *     a = [1, -2 cos(w0), 1 - alpha] / (1 + alpha).
 *
 * At z = e^{j w0} the raw numerator and denominator have the same
 * magnitude 2 alpha sin(w0), so the extractor peaks at exactly unity: the
 * property the slider calibration relies on.  Q only sets the -3 dB
 * bandwidth f0 / Q.
 */
sos_row band_sos(std::size_t band, double sample_rate) noexcept {
  if (!band_fits(band, sample_rate)) {
    return {0.0, 0.0, 0.0, 1.0, 0.0, 0.0};
  }
  const double w0 = 2.0 * std::numbers::pi *
                    static_cast<double>(EQ_BAND_FREQUENCY_HZ[band]) /
                    sample_rate;
  const double alpha = std::sin(w0) / (2.0 * static_cast<double>(EQ_BAND_Q));
  const double norm = 1.0 + alpha;
  return {
      alpha / norm,        0.0, -alpha / norm, 1.0, -2.0 * std::cos(w0) / norm,
      (1.0 - alpha) / norm};
}

float branch_weight(float gain_db) noexcept {
  // A - 1: the deviation of the requested gain from unity, which is what
  // the extractor branch has to contribute on top of the dry signal.  The
  // exponent is 20, not 10, because a slider expresses amplitude.
  return std::pow(10.0F, gain_db / 20.0F) - 1.0F;
}

std::complex<double> section_response(const sos_row& sos, double w) noexcept {
  const std::complex<double> z1 = std::polar(1.0, -w);
  const std::complex<double> z2 = z1 * z1;
  return (sos[0] + (sos[1] * z1) + (sos[2] * z2)) /
         (sos[3] + (sos[4] * z1) + (sos[5] * z2));
}

void response(std::span<const float, EQ_NUM_BANDS> gains_db, double sample_rate,
              std::span<const double> frequencies,
              std::span<std::complex<double>> response) {
  assert(response.size() == frequencies.size());
  std::array<sos_row, EQ_NUM_BANDS> sections{};
  std::array<double, EQ_NUM_BANDS> weights{};
  for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
    sections[band] = band_sos(band, sample_rate);
    weights[band] = branch_weight(gains_db[band]);
  }
  for (std::size_t i = 0; i < frequencies.size(); ++i) {
    const double w = 2.0 * std::numbers::pi * frequencies[i] / sample_rate;
    std::complex<double> h = 1.0;  // the dry branch
    for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
      h += weights[band] * section_response(sections[band], w);
    }
    response[i] = h;
  }
}

}  // namespace dsp::equalizer_design
