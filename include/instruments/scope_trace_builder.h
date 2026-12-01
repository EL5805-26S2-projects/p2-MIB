/* Constructor de la traza del osciloscopio: convierte el tramo de historial
 * que cae en la pantalla en una poligonal con al menos un vértice por
 * pixel, con mínimo y máximo por pixel o con interpolación sinc según
 * cuántas muestras haya en pantalla.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: FR-10 pide una poligonal con al menos un vértice por cada
 * uno de los P puntos; NFR-5 (eventos breves) y NFR-4 (fidelidad con pocas
 * muestras) piden dos métodos distintos según la escala (M1-04, M1-05).
 *
 * Modificación: la traza interpolada incluye un vértice en cada muestra.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Con menos muestras que pixeles, un pulso de una muestra solo
 * conservaba su altura si algún punto caía justo en su instante; las
 * pruebas de aceptación lo detectaron (NFR-5, M1-09).
 */

/**
 * @file scope_trace_builder.h
 * @brief Builds the polyline of one channel for the visible screen.
 */

#ifndef INSTRUMENTS_SCOPE_TRACE_BUILDER_H
#define INSTRUMENTS_SCOPE_TRACE_BUILDER_H

#include <cstddef>
#include <vector>

#include "dsp/bin_extrema.h"
#include "dsp/sample_history.h"
#include "dsp/windowed_sinc_interpolator.h"
#include "instruments/oscilloscope.h"

namespace instruments {

/**
 * @struct scope_window
 * @brief The part of the signal that the screen shows, in samples.
 *
 * Positions are absolute sample indices (fractional), the same axis as
 * dsp::sample_history: position p is the instant p / F_s.
 */
struct scope_window {
  /// Position of the left edge of the screen.
  double left = 0.0;
  /// Samples the screen spans: 10 divisions * s/div * F_s.
  double span = 0.0;
  /// Position of the frame's reference instant (trace time 0).
  double reference = 0.0;
  /// Sampling rate F_s, to turn positions into seconds.
  double sample_rate = 0.0;
  /// Points of the horizontal axis (P).
  std::size_t width = 0;
};

/**
 * @class scope_trace_builder
 * @brief Turns the samples on screen into the trace of one channel.
 *
 * @details
 * Two cases, decided by how many samples the screen spans compared with
 * its P points:
 *
 * - @b span >= P (one sample per pixel or more): the screen is split into
 *   P bins and each contributes its minimum and its maximum
 *   (dsp::bin_extrema), each at the instant of its own sample and in the
 *   order they happened.  Every sample reaches the screen, so a pulse of
 *   one sample keeps its full height at any scale (NFR-5), and the trace
 *   has at least one vertex per pixel (FR-10).
 *
 * - @b span < P (fewer samples than pixels): the trace is evaluated at P
 *   evenly spaced instants, both edges included, with the band-limited
 *   interpolator (dsp::windowed_sinc_interpolator), which follows the
 *   continuous signal with error far below 1 % up to 0.4 F_s (NFR-4).
 *   Every sample on screen is a vertex too, at its own instant, so a
 *   pulse of one sample keeps its full height at these scales as well
 *   (NFR-5).
 *
 * Vertex times are seconds from the reference instant:
 * (position - reference) / F_s.  Only points that the history can provide
 * are produced: bins without samples and instants outside
 * [begin_index(), end_index() - 1] are skipped, so the trace may be
 * shorter where the signal does not reach (for instance before the first
 * sample).  Vertices always go in non-decreasing time and inside the
 * screen.
 *
 * For exact interpolated values the history must hold K samples beyond
 * each instant (K = interpolator half width); the oscilloscope waits for
 * them before drawing a frame.
 *
 * Allocates only when the width grows (reserve() or a larger P); runs in
 * the instrument thread, never in the audio thread.
 */
class scope_trace_builder {
 public:
  /**
   * @brief Prepares the buffers for up to @p width points.
   * @param width  Largest P expected.
   */
  void reserve(std::size_t width);

  /**
   * @brief Builds the trace of one channel.
   *
   * @param history       Samples of the channel.
   * @param interpolator  Band-limited interpolator (shared by channels).
   * @param window        Visible part of the signal and its reference.
   * @param out           Receives the vertices; its previous content is
   *                      replaced.
   */
  void build(const dsp::sample_history& history,
             const dsp::windowed_sinc_interpolator& interpolator,
             const scope_window& window, std::vector<trace_vertex>& out);

 private:
  /// One vertex at absolute position @p position with value @p value.
  static trace_vertex vertex_at(double position, float value,
                                const scope_window& window) noexcept;

  /// The span >= P case: minimum and maximum per pixel.
  void build_extrema(const dsp::sample_history& history,
                     const scope_window& window,
                     std::vector<trace_vertex>& out);

  /// The span < P case: band-limited interpolation at P instants plus
  /// every sample on screen.
  static void build_interpolated(
      const dsp::sample_history& history,
      const dsp::windowed_sinc_interpolator& interpolator,
      const scope_window& window, std::vector<trace_vertex>& out);

  /// Extremes of each pixel, reused between frames.
  std::vector<dsp::bin_extremum> bins_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_SCOPE_TRACE_BUILDER_H
