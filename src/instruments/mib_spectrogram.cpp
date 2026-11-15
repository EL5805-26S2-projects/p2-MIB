/* Espectrograma de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M4.
 */

/**
 * @file mib_spectrogram.cpp
 * @brief Implementation of the group's spectrogram.
 */

#include "instruments/mib_spectrogram.h"

namespace instruments {

void mib_spectrogram::prepare(double sample_rate) {
  sample_rate_ = sample_rate;
}

void mib_spectrogram::configure(const spectrogram_settings& settings) {
  settings_ = settings;
}

void mib_spectrogram::push(std::span<const float> /*a*/,
                           std::span<const float> /*b*/) {}

std::size_t mib_spectrogram::render(std::vector<spectrogram_column>& columns) {
  columns.clear();
  return 0;
}

double mib_spectrogram::resolution_of(double window_seconds) const {
  return 1.0 / window_seconds;
}

double mib_spectrogram::window_of(double resolution_hz) const {
  return 1.0 / resolution_hz;
}

}  // namespace instruments