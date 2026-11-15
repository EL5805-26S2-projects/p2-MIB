/* Espectrograma de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M4.
 */

/**
 * @file mib_spectrogram.h
 * @brief The group's two-channel spectrogram.
 */

#ifndef INSTRUMENTS_MIB_SPECTROGRAM_H
#define INSTRUMENTS_MIB_SPECTROGRAM_H

#include <cstddef>
#include <span>
#include <vector>

#include "instruments/spectrogram.h"

namespace instruments {

/**
 * @class mib_spectrogram
 * @brief The group's spectrogram; make_spectrogram() creates it.
 *
 * For now it only keeps the sampling rate and the settings, and hands over
 * no column; milestone M4 computes them and defines the resolution of its
 * window.
 */
class mib_spectrogram final : public spectrogram {
 public:
  void prepare(double sample_rate) override;
  void configure(const spectrogram_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  std::size_t render(std::vector<spectrogram_column>& columns) override;
  /// @brief 1 / T_w until M4 fixes the window it uses.
  [[nodiscard]] double resolution_of(double window_seconds) const override;
  [[nodiscard]] double window_of(double resolution_hz) const override;

 private:
  double sample_rate_ = 0.0;
  spectrogram_settings settings_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_SPECTROGRAM_H