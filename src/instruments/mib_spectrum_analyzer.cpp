/* Analizador de espectro de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M2 y M3.
 */

/**
 * @file mib_spectrum_analyzer.cpp
 * @brief Implementation of the group's spectrum analyzer.
 */

#include "instruments/mib_spectrum_analyzer.h"

namespace instruments {

void mib_spectrum_analyzer::prepare(double sample_rate) {
  sample_rate_ = sample_rate;
}

void mib_spectrum_analyzer::configure(const spectrum_settings& settings) {
  settings_ = settings;
}

void mib_spectrum_analyzer::push(std::span<const float> /*a*/,
                                 std::span<const float> /*b*/) {}

bool mib_spectrum_analyzer::render(spectrum_frame& /*frame*/) {
  return false;
}

void mib_spectrum_analyzer::rearm() {}

}  // namespace instruments