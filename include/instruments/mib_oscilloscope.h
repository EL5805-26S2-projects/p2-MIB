/* Osciloscopio de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M1.
 */

/**
 * @file mib_oscilloscope.h
 * @brief The group's two-channel oscilloscope.
 */

#ifndef INSTRUMENTS_MIB_OSCILLOSCOPE_H
#define INSTRUMENTS_MIB_OSCILLOSCOPE_H

#include <span>

#include "instruments/oscilloscope.h"

namespace instruments {

/**
 * @class mib_oscilloscope
 * @brief The group's oscilloscope; make_oscilloscope() creates it.
 *
 * For now it only keeps the sampling rate and the settings, and hands over
 * no frame; milestone M1 computes the traces.
 */
class mib_oscilloscope final : public oscilloscope {
 public:
  void prepare(double sample_rate) override;
  void configure(const scope_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  bool render(scope_frame& frame) override;
  [[nodiscard]] scope_settings autoscale() override;
  void rearm() override;

 private:
  double sample_rate_ = 0.0;
  scope_settings settings_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_OSCILLOSCOPE_H