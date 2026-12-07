/* Eje de frecuencia de los instrumentos: los P puntos de la vista, los bordes
 * de la celda de cada punto y la separación local entre puntos, con eje
 * lineal o logarítmico.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-02 (#23). Componente compartido por el analizador y el
 * espectrograma. Las decisiones de diseño (solo geometría, objeto
 * inmutable y corrección de vistas inválidas hacia la vista válida más
 * cercana) las tomó Isaac a partir de alternativas presentadas.
 *
 * Modificación: exponer el límite inferior y la coordenada de la escala.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28: la GUI dibuja y navega la vista con la misma
 * coordenada y los mismos límites que la rejilla, y toma la vista de los
 * ajustes del analizador con la misma función que el instrumento (SSOT).
 */

/**
 * @file frequency_grid.h
 * @brief Points, cells and local spacing of the frequency axis of a view.
 */

#ifndef DSP_FREQUENCY_GRID_H
#define DSP_FREQUENCY_GRID_H

#include <cstddef>
#include <span>
#include <vector>

#include "instruments/spectrum_analyzer.h"

namespace dsp {

/// @brief Narrowest view the user may choose, F2 - F1, in Hz (FR-12).
inline constexpr double MIN_VIEW_SPAN_HZ = 20.0;
/// @brief Lowest F1 of a view with logarithmic axis, in Hz (FR-12).
inline constexpr double MIN_LOG_FREQUENCY_HZ = 10.0;
/// @brief Fewest points of a view: both ends must be included.
inline constexpr std::size_t MIN_VIEW_WIDTH = 2;

/**
 * @brief A region of the frequency axis as the user asks for it.
 *
 * Mirrors the view fields of instruments::spectrum_settings and
 * instruments::spectrogram_settings, so both instruments describe their
 * axis the same way.
 */
struct frequency_view {
  /// Points of the axis (P).
  std::size_t width = instruments::DEFAULT_WIDTH;
  /// Lower end, F1, in Hz.
  double low_frequency = 0.0;
  /// Upper end, F2, in Hz.
  double high_frequency = instruments::DEFAULT_HIGH_FREQUENCY;
  instruments::frequency_axis axis = instruments::frequency_axis::linear;

  bool operator==(const frequency_view&) const = default;
};

/// @brief The view fields of @p settings.
[[nodiscard]] frequency_view view_of(
    const instruments::spectrum_settings& settings);

/// @brief Lowest frequency a view with @p axis may reach: 0 Hz, or
///        MIN_LOG_FREQUENCY_HZ with a logarithmic axis.
[[nodiscard]] double lowest_frequency(instruments::frequency_axis axis);

/// @brief Coordinate of @p f on the scale of @p axis, in which the points
///        of a view are uniform: f on a linear axis, ln f on a
///        logarithmic one.
[[nodiscard]] double to_axis_scale(double f, instruments::frequency_axis axis);

/// @brief Frequency of the coordinate @p s on the scale of @p axis; the
///        inverse of to_axis_scale().
[[nodiscard]] double from_axis_scale(double s,
                                     instruments::frequency_axis axis);

/**
 * @brief The valid view nearest to @p view at sampling rate
 *        @p sample_rate.
 *
 * A valid view has at least MIN_VIEW_WIDTH points, lies in
 * [0, sample_rate/2] (in [MIN_LOG_FREQUENCY_HZ, sample_rate/2] with
 * logarithmic axis) and spans at least MIN_VIEW_SPAN_HZ.  A valid view is
 * returned unchanged.  Otherwise:
 *
 * - a width below MIN_VIEW_WIDTH becomes MIN_VIEW_WIDTH;
 * - a non-finite end becomes the default of instruments::spectrum_settings
 *   for that end;
 * - each end is clamped to the limits of the axis;
 * - a span below MIN_VIEW_SPAN_HZ, F1 >= F2 included, is widened to
 *   MIN_VIEW_SPAN_HZ around its centre and then shifted back inside the
 *   limits if it crossed one.
 *
 * DESIGN LORE: instruments::spectrum_analyzer::configure() returns void
 * and cannot report a bad view, and an instrument must never stop
 * because of one.  The GUI uses the same function so that what it shows
 * is exactly what the instruments compute.
 *
 * @param view         Requested view.
 * @param sample_rate  F_s, in Hz.
 * @throws std::invalid_argument if @p sample_rate is not finite or not
 *         large enough to hold a view of MIN_VIEW_SPAN_HZ.
 */
[[nodiscard]] frequency_view sanitize(const frequency_view& view,
                                      double sample_rate);

/**
 * @class frequency_grid
 * @brief The points of the frequency axis of a view, with the cell of
 *        each point and the local spacing between points.
 *
 * @details
 * The P points are uniformly spaced on the scale of the axis (linear or
 * logarithmic), from F1 to F2, both exactly included, as
 * instruments::spectrum_frame and instruments::spectrogram_column require.
 *
 * The cell of point k is the part of the axis closer to it than to its
 * neighbours, measured on the scale of the axis: it spans from the midpoint
 * with point k-1 to the midpoint with point k+1 (arithmetic midpoints on a
 * linear axis, geometric ones on a logarithmic axis).  The first and last
 * cells reach half a step beyond F1 and F2, clipped to [0, F_s/2].  Cells
 * tile the axis without gaps or overlaps.
 *
 * The local spacing of point k is (f[k+1] - f[k-1]) / 2, or the distance
 * to its only neighbour at both ends.  It is the delta of NFR-9.
 *
 * DESIGN LORE: Only the geometry of the axis lives here.  How fine each
 * instrument resolves (the resolution target and the window of the
 * analyzer, T_w of the spectrogram) is policy of the instrument and lives
 * in it.  The object is immutable: it is built in configure(), where
 * allocating memory is allowed, and only read afterwards.
 */
class frequency_grid {
 public:
  /**
   * @brief Builds the grid of sanitize(@p view, @p sample_rate).
   * @throws std::invalid_argument under the same conditions as sanitize().
   */
  frequency_grid(const frequency_view& view, double sample_rate);

  /// @brief The view actually used: the sanitized one.
  [[nodiscard]] const frequency_view& view() const {
    return view_;
  }
  /// @brief F_s, in Hz.
  [[nodiscard]] double sample_rate() const {
    return sample_rate_;
  }
  /// @brief Number of points, P.
  [[nodiscard]] std::size_t size() const {
    return points_.size();
  }

  /// @brief The P frequencies, in Hz, ascending.
  [[nodiscard]] std::span<const double> points() const {
    return points_;
  }
  /// @brief The P + 1 cell edges, in Hz: cell k is
  ///        [edges()[k], edges()[k + 1]).
  [[nodiscard]] std::span<const double> edges() const {
    return edges_;
  }
  /// @brief Local spacing of each of the P points, in Hz.
  [[nodiscard]] std::span<const double> spacing() const {
    return spacing_;
  }
  /// @brief Smallest local spacing of the view, in Hz.
  [[nodiscard]] double min_spacing() const {
    return min_spacing_;
  }

 private:
  frequency_view view_;
  double sample_rate_;
  std::vector<double> points_;
  std::vector<double> edges_;
  std::vector<double> spacing_;
  double min_spacing_;
};

}  // namespace dsp

#endif  // DSP_FREQUENCY_GRID_H
