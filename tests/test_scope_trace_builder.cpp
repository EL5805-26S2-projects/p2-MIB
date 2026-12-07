/* Pruebas del constructor de la traza: elección del método según muestras
 * por pixel, pulsos de una muestra (NFR-5), fidelidad con pocas muestras
 * (NFR-4), vértices ordenados y dentro de la pantalla (FR-10).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que la traza cumple FR-10, NFR-4 y NFR-5 con
 * varias Fs, anchos P y escalas antes de integrarla al cuadro (M1-04,
 * M1-05).
 *
 * Modificación: pulso de una muestra con menos muestras que pixeles.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Cubrir NFR-5 también en las escalas con interpolación
 * (M1-09).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#include "dsp/sample_history.h"
#include "dsp/windowed_sinc_interpolator.h"
#include "instruments/scope_trace_builder.h"

namespace {

using instruments::scope_window;
using instruments::trace_vertex;

constexpr double PI = std::numbers::pi;

/// History of @p count samples with value f(n).
template <typename F>
dsp::sample_history make_history(std::size_t count, F f) {
  dsp::sample_history h(count);
  std::vector<float> s(count);
  for (std::size_t n = 0; n < count; ++n) {
    s[n] = f(static_cast<double>(n));
  }
  h.push(s);
  return h;
}

/// Checks FR-10: times non-decreasing and inside the screen.
void expect_ordered_and_on_screen(const std::vector<trace_vertex>& trace,
                                  const scope_window& w) {
  const double left = (w.left - w.reference) / w.sample_rate;
  const double right = (w.left + w.span - w.reference) / w.sample_rate;
  for (std::size_t k = 0; k < trace.size(); ++k) {
    EXPECT_GE(trace[k].time, left - 1e-12);
    EXPECT_LE(trace[k].time, right + 1e-12);
    if (k > 0) {
      EXPECT_GE(trace[k].time, trace[k - 1].time);
    }
  }
}

}  // namespace

// With P = 0, a non-positive span or no sampling rate the trace is empty.
TEST(ScopeTraceBuilderTest, NothingToDrawGivesAnEmptyTrace) {
  const auto h = make_history(100, [](double) { return 1.0f; });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  std::vector<trace_vertex> out{{0.0, 1.0f}};
  b.build(h, interp, scope_window{0.0, 50.0, 0.0, 48000.0, 0}, out);
  EXPECT_TRUE(out.empty());
  b.build(h, interp, scope_window{0.0, 0.0, 0.0, 48000.0, 10}, out);
  EXPECT_TRUE(out.empty());
}

// Many samples per pixel: at least one vertex per pixel (FR-10), in order
// and on screen, and times measured from the reference.
TEST(ScopeTraceBuilderTest, ManySamplesPerPixelUsesMinAndMax) {
  const double fs = 48000.0;
  const auto h = make_history(60000, [&](double n) {
    return static_cast<float>(0.5 * std::sin(2.0 * PI * 1000.0 * n / fs));
  });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  const scope_window w{1000.0, 48000.0, 25000.0, fs, 1000};  // 48 / pixel
  std::vector<trace_vertex> out;
  b.build(h, interp, w, out);
  EXPECT_GE(out.size(), w.width);
  EXPECT_LE(out.size(), 2 * w.width);
  expect_ordered_and_on_screen(out, w);
  // The first vertex lies in the first pixel (48 samples wide).
  EXPECT_GE(out.front().time, (1000.0 - 25000.0) / fs);
  EXPECT_LT(out.front().time, (1000.0 + 48.0 - 25000.0) / fs);
}

// NFR-5: a pulse of one sample of amplitude a gives a vertex of value a
// (+-1 %) at every horizontal scale with more samples than pixels.
TEST(ScopeTraceBuilderTest, AOneSamplePulseIsVisibleAtEveryScale) {
  const std::size_t pulse = 70001;
  const auto h = make_history(200000, [&](double n) {
    return n == static_cast<double>(pulse) ? 0.7f : 0.0f;
  });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  for (std::size_t width : {640u, 1000u, 1920u}) {
    for (double span : {2000.0, 9999.5, 48000.0, 130000.0}) {
      const scope_window w{pulse - span * 0.37, span, 0.0, 44100.0, width};
      std::vector<trace_vertex> out;
      b.build(h, interp, w, out);
      float highest = 0.0f;
      for (const auto& v : out) {
        highest = std::max(highest, v.value);
      }
      EXPECT_NEAR(highest, 0.7f, 0.007f)
          << "P = " << width << ", span = " << span;
    }
  }
}

// NFR-4: fewer samples than pixels; each vertex of a sine up to 0.4 F_s is
// within 1 % of the continuous sine, and there are P interpolated vertices
// plus one per sample on screen, the first and last on the screen edges.
TEST(ScopeTraceBuilderTest, FewSamplesPerPixelFollowsTheContinuousSine) {
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  for (double fs : {22050.0, 48000.0, 96000.0}) {
    for (double ratio : {0.05, 0.25, 0.4}) {
      const double f = ratio * fs;
      const double amplitude = 0.6;
      const auto h = make_history(4000, [&](double n) {
        return static_cast<float>(amplitude * std::sin(2.0 * PI * f * n / fs));
      });
      const scope_window w{1000.3, 480.0, 1200.0, fs, 1000};
      std::vector<trace_vertex> out;
      b.build(h, interp, w, out);
      ASSERT_GE(out.size(), w.width);
      ASSERT_LE(out.size(), 2 * w.width);
      expect_ordered_and_on_screen(out, w);
      double worst = 0.0;
      for (const auto& v : out) {
        const double position = v.time * fs + w.reference;
        const double exact = amplitude * std::sin(2.0 * PI * f * position / fs);
        worst = std::max(worst, std::fabs(v.value - exact));
      }
      EXPECT_LT(worst, 0.01 * amplitude)
          << "fs = " << fs << ", F/Fs = " << ratio;
    }
  }
}

// The two vertices of a pixel go in the order their samples happened:
// a falling step puts the maximum before the minimum.
TEST(ScopeTraceBuilderTest, MinAndMaxKeepTheirOrderInTime) {
  const auto h =
      make_history(100, [](double n) { return n < 50.0 ? 1.0f : -1.0f; });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  const scope_window w{40.0, 20.0, 40.0, 1000.0, 1};  // one pixel, 20 samples
  std::vector<trace_vertex> out;
  b.build(h, interp, w, out);
  ASSERT_EQ(out.size(), 2u);
  EXPECT_FLOAT_EQ(out[0].value, 1.0f);
  EXPECT_FLOAT_EQ(out[1].value, -1.0f);
  EXPECT_LT(out[0].time, out[1].time);
}

// Where the screen reaches beyond the history (before the first sample or
// after the newest one) no vertex is made up.
TEST(ScopeTraceBuilderTest, SkipsTheScreenBeyondTheHistory) {
  const auto h = make_history(500, [](double) { return 0.3f; });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  std::vector<trace_vertex> out;
  // Interpolated case: screen [-100, 100), history [0, 500).
  const scope_window early{-100.0, 200.0, 0.0, 1000.0, 1000};
  b.build(h, interp, early, out);
  ASSERT_FALSE(out.empty());
  EXPECT_GE(out.front().time, 0.0);
  EXPECT_LT(out.size(), early.width);
  // Min/max case: screen [400, 1400), only 100 samples exist.
  const scope_window late{400.0, 1000.0, 0.0, 1000.0, 100};
  b.build(h, interp, late, out);
  EXPECT_EQ(out.size(), 10u);  // 10 pixels of 10 samples, constant signal
  EXPECT_LE(out.back().time, 0.499 + 1e-12);
}

// NFR-5 with fewer samples than pixels: the sample of the pulse is a vertex
// of its own, so the trace reaches its full height wherever the evenly
// spaced points fall (here none falls on it: left is fractional).
TEST(ScopeTraceBuilderTest, AOneSamplePulseIsVisibleWithFewSamples) {
  const auto h =
      make_history(2000, [](double n) { return n == 1000.0 ? 0.7f : 0.0f; });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  for (std::size_t width : {640u, 1000u, 1920u}) {
    for (double span : {4.8, 9.6, 48.0, 480.0}) {
      const scope_window w{1000.0 - span * 0.4321, span, 1000.0, 48000.0,
                           width};
      std::vector<trace_vertex> out;
      b.build(h, interp, w, out);
      float highest = 0.0f;
      for (const auto& v : out) {
        highest = std::max(highest, v.value);
      }
      EXPECT_FLOAT_EQ(highest, 0.7f) << "P = " << width << ", span = " << span;
      expect_ordered_and_on_screen(out, w);
    }
  }
}

// A sample that falls exactly on an evenly spaced point replaces it: one
// vertex, not two, at that instant.
TEST(ScopeTraceBuilderTest, ASampleOnAPointIsNotRepeated) {
  const auto h =
      make_history(100, [](double n) { return static_cast<float>(n); });
  const dsp::windowed_sinc_interpolator interp;
  instruments::scope_trace_builder b;
  // Points at 40, 40.5, ..., 50: every other one is a sample.
  const scope_window w{40.0, 10.0, 40.0, 1000.0, 21};
  std::vector<trace_vertex> out;
  b.build(h, interp, w, out);
  EXPECT_EQ(out.size(), 21u);  // 11 samples + 10 points between them
  for (std::size_t k = 1; k < out.size(); ++k) {
    EXPECT_GT(out[k].time, out[k - 1].time);
  }
}
