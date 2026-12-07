/* Enlace entre la GUI y el espectrograma: ajustes hacia el instrumento,
 * parámetros de la imagen hacia la reducción por píxel y la imagen ya
 * reducida de vuelta a la GUI.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-3, NFR-21): la pantalla necesita las
 * columnas del espectrograma sin perder ninguna y con el máximo por píxel
 * ya calculado, para poder dibujar A arriba, B abajo y desplazar la imagen
 * con la señal.
 */

/**
 * @file spectrogram_link.h
 * @brief Settings, display parameters and reduced image of the spectrogram.
 */

#ifndef APP_SPECTROGRAM_LINK_H
#define APP_SPECTROGRAM_LINK_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "app/instrument_link.h"
#include "instruments/instrument_types.h"
#include "instruments/spectrogram.h"

namespace app {

/// @brief Shortest visible time span FR-16 allows, in seconds.
inline constexpr double MIN_VISIBLE_SECONDS = 1.0;

/// @brief Longest visible time span FR-16 allows, in seconds.
inline constexpr double MAX_VISIBLE_SECONDS = 30.0;

/// @brief Visible time span used until the GUI chooses another one.
inline constexpr double DEFAULT_VISIBLE_SECONDS = 10.0;

/**
 * @brief What only changes how the spectrogram is drawn (not computed).
 *
 * The instrument returns columns with linear magnitudes; the visible time
 * span and the number of time pixels are GUI choices.  They travel to the
 * instrument thread only so that the maximum per pixel is computed once,
 * where the columns are, instead of copying every column to the GUI.
 */
struct spectrogram_display {
  /// Visible time span, in seconds, clamped to
  /// [MIN_VISIBLE_SECONDS, MAX_VISIBLE_SECONDS].
  double visible_seconds = DEFAULT_VISIBLE_SECONDS;
  /// Time pixels across the image: the width of the display, in pixels.
  std::size_t time_bins = instruments::DEFAULT_WIDTH;
};

/**
 * @brief @p display made valid: span clamped and at least one pixel.
 * @param display  Requested display.
 * @return The valid display nearest to @p display.
 */
[[nodiscard]] inline spectrogram_display sanitize(
    const spectrogram_display& display) {
  spectrogram_display out = display;
  if (!std::isfinite(out.visible_seconds)) {
    out.visible_seconds = DEFAULT_VISIBLE_SECONDS;
  }
  out.visible_seconds =
      std::clamp(out.visible_seconds, MIN_VISIBLE_SECONDS, MAX_VISIBLE_SECONDS);
  out.time_bins = std::max<std::size_t>(out.time_bins, 1);
  return out;
}

/// @brief Everything the GUI sends to the instrument thread.
struct spectrogram_link_settings {
  /// Settings of the instrument (frequency axis, window, overlap and
  /// visible channels).
  instruments::spectrogram_settings instrument;
  /// How the image is reduced for the screen.
  spectrogram_display display;
};

/**
 * @brief The image the GUI draws: every time pixel already holds the
 *        maximum of the spectrogram columns that fall in it.
 *
 * @details
 * Row-major layout: `magnitudes[ch][i * frequency_points + k]` is time
 * pixel @p i (oldest first) at frequency point @p k (lowest first).  An
 * empty vector means the channel is not visible.  Times are seconds since
 * prepare(); the image spans [start_time, end_time].
 */
struct spectrogram_frame {
  double start_time = 0.0;           ///< Time of the left edge, in seconds.
  double end_time = 0.0;             ///< Time of the right edge, in seconds.
  double bin_seconds = 0.0;          ///< Duration of one time pixel.
  std::size_t time_bins = 0;         ///< Time pixels across the image.
  std::size_t frequency_points = 0;  ///< Points of the frequency axis (P).
  std::array<std::vector<float>, instruments::CHANNEL_COUNT> magnitudes;
  /// Largest magnitude of each channel in this image; provisional aid for
  /// the brightness of #40, replaced by the colour scale of #41.
  std::array<float, instruments::CHANNEL_COUNT> peak{};
};

/// @brief Settings to the instrument, reduced image back to the GUI (see
///        app::instrument_link).
using spectrogram_link =
    instrument_link<spectrogram_link_settings, spectrogram_frame>;

}  // namespace app

#endif  // APP_SPECTROGRAM_LINK_H
