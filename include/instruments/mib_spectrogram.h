/* Espectrograma de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M4.
 *
 * Modificación: ventanas con traslape y cadencia de las columnas.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: el grupo (EL5805)
 * Razón guía: #38 (FR-17, NFR-19, NFR-20): componer un segmentador que
 * decide las ventanas completas y entrega una columna por avance H, con su
 * instante en el centro de la ventana.
 */

/**
 * @file mib_spectrogram.h
 * @brief The group's two-channel spectrogram.
 */

#ifndef INSTRUMENTS_MIB_SPECTROGRAM_H
#define INSTRUMENTS_MIB_SPECTROGRAM_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "dsp/spectrogram_segmenter.h"
#include "instruments/spectrogram.h"

namespace instruments {

/**
 * @class mib_spectrogram
 * @brief The group's spectrogram; make_spectrogram() creates it.
 *
 * For now it counts the samples received, divides them into windows of
 * T_w that advance H = (1 - o) T_w, and hands over one column per window
 * with its instant at the centre of the window.  A later step fills the
 * magnitudes on the points of the frequency axis.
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
  /// Derives the window length and hop of settings_ at sample_rate_.
  void refresh_timing();

  double sample_rate_ = 0.0;
  spectrogram_settings settings_;
  dsp::spectrogram_segmenter segmenter_;
  /// Samples pushed since prepare().
  std::int64_t received_ = 0;
  /// Scratch space for the windows completed by one push().
  std::vector<dsp::spectrogram_segmenter::window> windows_;
  /// Columns completed but not handed over by render().
  std::vector<spectrogram_column> pending_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_SPECTROGRAM_H