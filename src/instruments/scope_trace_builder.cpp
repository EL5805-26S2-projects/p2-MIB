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
 * @file scope_trace_builder.cpp
 * @brief Implementation of the trace builder.
 */

#include "instruments/scope_trace_builder.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace instruments {

/**
 * @brief Grows the buffers to @p width points (allocates only if needed).
 * @param width  Largest P expected.
 */
void scope_trace_builder::reserve(std::size_t width) {
  bins_.reserve(width);
}

/**
 * @brief Chooses the method and builds the trace.
 *
 * @details
 * Input: the history of one channel, the interpolator and the window
 * (left edge, span, reference, F_s and P).
 * Output: @p out cleared and filled with the vertices.
 * Restriction: with P = 0, a non-positive span or no sampling rate there
 * is nothing to draw and @p out stays empty.
 *
 * The method changes at span = P: with exactly one sample per pixel the
 * min/max case still has one sample in every bin.  Room for 2P vertices
 * (two per bin at most) is reserved up front, so push_back() does not
 * reallocate in the middle of a frame.
 *
 * @param history       Samples of the channel.
 * @param interpolator  Band-limited interpolator.
 * @param window        Visible part of the signal.
 * @param out           Receives the vertices.
 */
void scope_trace_builder::build(
    const dsp::sample_history& history,
    const dsp::windowed_sinc_interpolator& interpolator,
    const scope_window& window, std::vector<trace_vertex>& out) {
  out.clear();
  if (window.width == 0 || !(window.span > 0.0) ||
      !(window.sample_rate > 0.0)) {
    return;
  }
  out.reserve(2 * window.width + 1);
  if (window.span >= static_cast<double>(window.width)) {
    build_extrema(history, window, out);
  } else {
    build_interpolated(history, interpolator, window, out);
  }
}

/**
 * @brief Vertex for an absolute position.
 *
 * @details
 * The trace time is measured from the reference instant: a position p
 * (in samples) is (p - reference) / F_s seconds from it.
 *
 * @param position  Absolute position, in samples.
 * @param value     Amplitude, in FS.
 * @param window    Gives the reference and F_s.
 * @return The vertex.
 */
trace_vertex scope_trace_builder::vertex_at(
    double position, float value, const scope_window& window) noexcept {
  return {(position - window.reference) / window.sample_rate, value};
}

/**
 * @brief Minimum and maximum of each of the P pixels.
 *
 * @details
 * Pixel k covers positions [left + k w, left + (k+1) w) with w = span / P
 * samples (w >= 1 here).  dsp::bin_extrema puts every sample in exactly
 * one pixel and returns, for each, the minimum and the maximum with their
 * indices.
 *
 * Order: the two vertices of a pixel are placed at the instants of their
 * own samples, earliest first.  Since every sample of pixel k is earlier
 * than every sample of pixel k + 1, the whole trace goes in
 * non-decreasing time, as the interface requires, and the polyline draws
 * the vertical stroke from the minimum to the maximum (or back) inside the
 * pixel.  When both come from the same sample (one sample in the pixel,
 * or a constant signal) only one vertex is added.
 *
 * Pixels without samples (the screen reaches beyond the history) add no
 * vertex.
 *
 * @param history  Samples of the channel.
 * @param window   Visible part of the signal.
 * @param out      Receives the vertices.
 */
void scope_trace_builder::build_extrema(const dsp::sample_history& history,
                                        const scope_window& window,
                                        std::vector<trace_vertex>& out) {
  bins_.resize(window.width);
  const double pixel = window.span / static_cast<double>(window.width);
  dsp::bin_extrema(history, window.left, pixel, bins_);

  for (const auto& bin : bins_) {
    if (bin.empty()) {
      continue;
    }
    const auto min_pos = static_cast<double>(bin.min_index);
    const auto max_pos = static_cast<double>(bin.max_index);
    if (bin.min_index == bin.max_index) {
      out.push_back(vertex_at(min_pos, bin.minimum, window));
    } else if (bin.min_index < bin.max_index) {
      out.push_back(vertex_at(min_pos, bin.minimum, window));
      out.push_back(vertex_at(max_pos, bin.maximum, window));
    } else {
      out.push_back(vertex_at(max_pos, bin.maximum, window));
      out.push_back(vertex_at(min_pos, bin.minimum, window));
    }
  }
}

/**
 * @brief Band-limited values at P evenly spaced instants, plus every
 *        sample on screen.
 *
 * @details
 * Point k is at position left + k * span / (P - 1), k = 0 .. P - 1, so the
 * first point lies on the left edge and the last on the right edge (with
 * P = 1, the single point sits on the left edge).  Each value comes from
 * the windowed-sinc interpolator.
 *
 * Every sample on screen is also a vertex, at its own instant and with its
 * own value.  Why: a pulse of one sample is not band-limited, so between
 * samples the interpolation shows it smaller (sinc(0.3) = 0.86 of its
 * height 0.3 samples away); only at the sample instant does the trace
 * reach the full height NFR-5 asks for.  On a band-limited signal the
 * sample values are exactly the continuous signal there, so NFR-4 is not
 * affected.  There are fewer than P samples on screen in this case, so
 * the trace has between P and 2P vertices.
 *
 * Both sequences are increasing, so they are merged in order (like the
 * merge step of merge sort): at each step the earlier position goes
 * first; a sample that coincides with a point (within 1e-9 samples)
 * replaces it, since its value is the exact one.
 *
 * Points are interpolated only where the kernel has all its samples on
 * the old side (from oldest + K - 1 on; on the new side the oscilloscope
 * already waits for K samples after the screen) and up to the newest
 * sample: closer to the start of the history the missing taps would
 * attenuate the value, and outside it the signal is unknown, so drawing
 * there would invent signal.  The samples themselves are always exact.
 *
 * @param history       Samples of the channel.
 * @param interpolator  Band-limited interpolator.
 * @param window        Visible part of the signal.
 * @param out           Receives the vertices.
 */
void scope_trace_builder::build_interpolated(
    const dsp::sample_history& history,
    const dsp::windowed_sinc_interpolator& interpolator,
    const scope_window& window, std::vector<trace_vertex>& out) {
  constexpr double SAME_INSTANT = 1e-9;
  const auto oldest = static_cast<double>(history.begin_index());
  const auto newest = static_cast<double>(history.end_index() - 1);
  // First instant whose kernel has all its taps inside the history.
  const double first_full =
      oldest + static_cast<double>(interpolator.half_width()) - 1.0;
  const double step = window.width > 1
                          ? window.span / static_cast<double>(window.width - 1)
                          : 0.0;
  const double right = window.left + window.span;

  // Samples on screen and in the history: [first_sample, last_sample].
  auto sample =
      static_cast<std::int64_t>(std::ceil(std::max(window.left, oldest)));
  const auto last_sample =
      static_cast<std::int64_t>(std::floor(std::min(right, newest)));

  std::size_t k = 0;
  while (k < window.width || sample <= last_sample) {
    const double point = k < window.width
                             ? window.left + static_cast<double>(k) * step
                             : std::numeric_limits<double>::infinity();
    const auto sample_position = sample <= last_sample
                                     ? static_cast<double>(sample)
                                     : std::numeric_limits<double>::infinity();
    if (sample_position <= point + SAME_INSTANT) {
      // The sample comes first (or at the same instant): exact value.
      out.push_back(vertex_at(sample_position, history.at(sample), window));
      if (std::fabs(sample_position - point) <= SAME_INSTANT) {
        ++k;  // the point at the same instant is replaced by the sample
      }
      ++sample;
      continue;
    }
    if (point >= first_full && point <= newest) {
      out.push_back(
          vertex_at(point, interpolator.interpolate(history, point), window));
    }
    ++k;
  }
}

}  // namespace instruments
