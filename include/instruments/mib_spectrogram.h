/* Espectrograma de dos canales del grupo: una columna de magnitud
 * calibrada por cada avance H de ventanas con traslape, sin huecos ni
 * repeticiones, en los puntos del eje de frecuencia lineal o logarítmico.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M4.
 *
 * Modificación: ventanas con traslape y cadencia de las columnas.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #38 (FR-17, NFR-19, NFR-20): componer un segmentador que
 * decide las ventanas completas y entrega una columna por avance H, con su
 * instante en el centro de la ventana.
 *
 * Modificación: magnitud calibrada en los puntos del eje de frecuencia.
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #39 (FR-16, FR-18, NFR-17, NFR-18): reutilizar la rejilla de
 * M2-02 y la ventana y calibración de M2-03, con un valor por punto.
 *
 * Modificación: descripción del encabezado, que todavía decía «esqueleto
 * inicial».
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: el encabezado describía la clase vacía de M0 y no lo que
 * hace el instrumento terminado.
 */

/**
 * @file mib_spectrogram.h
 * @brief The group's two-channel spectrogram.
 */

#ifndef INSTRUMENTS_MIB_SPECTROGRAM_H
#define INSTRUMENTS_MIB_SPECTROGRAM_H

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "dsp/frequency_grid.h"
#include "dsp/sample_history.h"
#include "dsp/spectrogram_segmenter.h"
#include "dsp/spectrum_estimator.h"
#include "instruments/spectrogram.h"

namespace instruments {

/**
 * @class mib_spectrogram
 * @brief The group's spectrogram; make_spectrogram() creates it.
 *
 * @details
 * push() stores the samples of A and B in a dsp::sample_history per channel,
 * divides the signal into windows of T_w that advance H = (1 - o) T_w, and
 * computes one column per complete window at once.  Each column's instant
 * is the centre of its window.  The magnitude of each point of the frequency
 * axis is the calibrated dsp::spectrum_estimator followed by
 * dsp::cell_peaks, as in the analyzer; only the visible channels are
 * computed.  render() hands over the columns completed since the previous
 * call.
 *
 * The grid, the estimator and the history capacity are built in prepare()
 * and configure(), where allocating and planning FFTW is allowed; push()
 * and render() only use them.
 */
class mib_spectrogram final : public spectrogram {
 public:
  void prepare(double sample_rate) override;
  void configure(const spectrogram_settings& settings) override;
  void push(std::span<const float> a, std::span<const float> b) override;
  std::size_t render(std::vector<spectrogram_column>& columns) override;
  /// @brief Resolution, in Hz, of a window of @p window_seconds.
  [[nodiscard]] double resolution_of(double window_seconds) const override;
  [[nodiscard]] double window_of(double resolution_hz) const override;

 private:
  /// Builds the grid, estimator, buffers and segmenter timing for settings_
  /// and sample_rate_.
  void rebuild();

  /// Fills the magnitudes of @p column from its window.
  void compute_column(const dsp::spectrogram_segmenter::window& window,
                      spectrogram_column& column);

  double sample_rate_ = 0.0;
  spectrogram_settings settings_;
  dsp::spectrogram_segmenter segmenter_;
  /// Recent samples of each channel, addressed by absolute index.
  std::array<dsp::sample_history, CHANNEL_COUNT> history_;
  /// Samples pushed since prepare().
  std::int64_t received_ = 0;
  /// Scratch space for the windows completed by one push().
  std::vector<dsp::spectrogram_segmenter::window> windows_;
  /// Columns completed but not handed over by render().
  std::vector<spectrogram_column> pending_;

  // Derived from settings_ and sample_rate_ by rebuild().
  std::optional<dsp::frequency_grid> grid_;
  std::optional<dsp::spectrum_estimator> estimator_;
  std::size_t window_length_ = 0;
  std::vector<float> window_;               ///< N samples of one channel.
  std::vector<std::complex<float>> fine_;   ///< Values on the fine grid.
  std::vector<std::complex<float>> cells_;  ///< One value per point.
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_SPECTROGRAM_H