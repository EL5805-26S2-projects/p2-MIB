/* Analizador de espectro de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M2 y M3.
 */

/**
 * @file mib_spectrum_analyzer.h
 * @brief The group's two-channel spectrum analyzer.
 */

#ifndef INSTRUMENTS_MIB_SPECTRUM_ANALYZER_H
#define INSTRUMENTS_MIB_SPECTRUM_ANALYZER_H

#include <span>

#include "instruments/spectrum_analyzer.h"

namespace instruments {

/**
 * @class mib_spectrum_analyzer
 * @brief The group's spectrum analyzer; make_spectrum_analyzer() creates
 *        it.
 *
 * For now it only keeps the sampling rate and the settings, and hands over
 * no frame; milestones M2 and M3 compute the spectra.
 */
class mib_spectrum_analyzer final : public spectrum_analyzer {
 public:
  void prepare(double sample_rate) override;
  void configure(const spectrum_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  bool render(spectrum_frame& frame) override;
  void rearm() override;

 private:
  double sample_rate_ = 0.0;
  spectrum_settings settings_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_SPECTRUM_ANALYZER_H