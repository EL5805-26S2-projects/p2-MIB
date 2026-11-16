/* Osciloscopio de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M1.
 */

/**
 * @file mib_oscilloscope.cpp
 * @brief Implementation of the group's oscilloscope.
 */

#include "instruments/mib_oscilloscope.h"

namespace instruments {

void mib_oscilloscope::prepare(double sample_rate) {
  sample_rate_ = sample_rate;
}

void mib_oscilloscope::configure(const scope_settings& settings) {
  settings_ = settings;
}

void mib_oscilloscope::push(std::span<const float> /*a*/,
                            std::span<const float> /*b*/) {}

bool mib_oscilloscope::render(scope_frame& /*frame*/) {
  return false;
}

scope_settings mib_oscilloscope::autoscale() {
  return settings_;
}

void mib_oscilloscope::rearm() {}

}  // namespace instruments