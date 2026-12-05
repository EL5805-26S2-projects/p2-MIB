/* Reducción del espectrograma a la imagen de la pantalla: cada píxel de
 * tiempo toma el máximo de las columnas que caen en él.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-21): cuando hay más columnas que
 * píxeles, dibujar el máximo conserva una senoidal que dura una sola
 * ventana; la reducción se hace en el hilo de los instrumentos para no
 * copiar todas las columnas a la GUI.
 */

/**
 * @file spectrogram_reducer.h
 * @brief Maximum of the spectrogram columns of each time pixel.
 */

#ifndef APP_SPECTROGRAM_REDUCER_H
#define APP_SPECTROGRAM_REDUCER_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "app/spectrogram_link.h"
#include "instruments/instrument_types.h"
#include "instruments/spectrogram.h"

namespace app {

/**
 * @class spectrogram_reducer
 * @brief Accumulates spectrogram columns and builds the reduced image.
 *
 * @details
 * Time is divided into bins of `visible_seconds / time_bins`, anchored to
 * absolute time (bin k covers [k*bin_seconds, (k+1)*bin_seconds)).  Each
 * column falls in one bin by its centre, and the bin keeps the element-wise
 * maximum of every column in it, so a peak that lasts a single window is
 * never lost.  Only the bins that can still be on screen are kept, so the
 * memory does not grow with the duration of the signal.
 *
 * The class does not draw or use Qt; app::instrument_worker feeds it from
 * the instrument thread and app::spectrogram_link carries the result to the
 * GUI.
 */
class spectrogram_reducer {
 public:
  /// @brief Applies @p display and restarts the image if the bin grid
  ///        changed.
  void configure(const spectrogram_display& display);

  /// @brief Channels whose magnitudes are kept and drawn.
  void set_visible(const std::array<bool, instruments::CHANNEL_COUNT>& visible);

  /// @brief Forgets every column; keeps the display and the visibility.
  void reset();

  /**
   * @brief Adds the columns completed by the instrument.
   * @param columns  Columns oldest first, as spectrogram::render() returns.
   */
  void append(std::span<const instruments::spectrogram_column> columns);

  /**
   * @brief Replaces @p frame with the current image.
   *
   * Time pixels without any column are left at zero.  The frame keeps its
   * vectors so repeated calls do not allocate once they have grown.
   */
  void build(spectrogram_frame& frame) const;

  /// @brief Whether no column has been added since reset().
  [[nodiscard]] bool empty() const noexcept {
    return bins_.empty();
  }

  /// @brief Display parameters in use.
  [[nodiscard]] const spectrogram_display& display() const noexcept {
    return display_;
  }

 private:
  /// One time pixel: the maximum magnitude of its columns, per channel.
  struct bin {
    std::int64_t index = 0;
    std::array<std::vector<float>, instruments::CHANNEL_COUNT> magnitudes;
  };

  spectrogram_display display_;
  double bin_seconds_ = DEFAULT_VISIBLE_SECONDS / instruments::DEFAULT_WIDTH;
  std::array<bool, instruments::CHANNEL_COUNT> visible_{false, false};
  std::size_t frequency_points_ = 0;
  std::deque<bin> bins_;
};

}  // namespace app

#endif  // APP_SPECTROGRAM_REDUCER_H
