/* Pruebas de aceptación de la fase de X y Y por la interfaz del analizador:
 * NFR-13 en una malla de Fs, vistas, frecuencias, niveles y pendientes,
 * fase oculta sin disparo, ambos canales y retardo entre A y B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02, FR-14, NFR-13): plan de pruebas acordado antes
 * de implementar; como el arnés, acepta el 90 % de los casos y resume el
 * peor.
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "dsp/trigger_phase.h"
#include "instruments/spectrum_analyzer.h"
#include "spectrum_test_support.h"

namespace {

using instruments::channel;
using instruments::frequency_axis;
using instruments::slope;
using instruments::spectrum_analyzer;
using instruments::spectrum_frame;
using instruments::spectrum_point;
using instruments::spectrum_quantity;
using instruments::spectrum_settings;
using instruments::spectrum_trigger_mode;
using spectrum_test::make;
using spectrum_test::summary;

constexpr double AMPLITUDE = 0.5;
constexpr double PI = std::numbers::pi;
/// Longest signal pushed while waiting for a triggered frame, in s.
constexpr double MAX_WAIT_SECONDS = 4.0;
constexpr std::size_t BLOCK = 4096;

/// Settings of a view with the trigger in normal mode.
spectrum_settings triggered(double low, double high, frequency_axis axis,
                            float level, slope edge,
                            spectrum_quantity quantity) {
  auto s = spectrum_test::view(1000, low, high, axis, quantity);
  s.trigger_mode = spectrum_trigger_mode::normal;
  s.trigger = {channel::a, level, edge};
  return s;
}

/// Pushes a(n) and b(n) = a(n - delay) in blocks until the analyzer hands
/// over a frame, or MAX_WAIT_SECONDS of signal.
std::optional<spectrum_frame> first_frame(spectrum_analyzer& analyzer,
                                          double fs, double f, double phase,
                                          std::size_t delay = 0) {
  spectrum_frame frame;
  for (std::size_t first = 0;
       static_cast<double>(first) < MAX_WAIT_SECONDS * fs; first += BLOCK) {
    const auto a =
        spectrum_test::tone(AMPLITUDE, f, fs, first, BLOCK, 0, phase);
    const auto b = spectrum_test::tone(
        AMPLITUDE, f, fs, first, BLOCK, delay,
        phase - (2.0 * PI * f * static_cast<double>(delay) / fs));
    analyzer.push(a, b);
    if (analyzer.render(frame)) {
      return frame;
    }
  }
  return std::nullopt;
}

/// The point of largest magnitude.
const spectrum_point& strongest(const std::vector<spectrum_point>& points) {
  std::size_t best = 0;
  for (std::size_t k = 1; k < points.size(); ++k) {
    if (points[k].magnitude > points[best].magnitude) {
      best = k;
    }
  }
  return points[best];
}

/// Phase of the cosine at a crossing of @p level with @p edge, in degrees.
double crossing_phase(float level, slope edge) {
  const double phase = std::acos(level / AMPLITUDE) * 180.0 / PI;
  return edge == slope::rising ? -phase : phase;
}

struct view_case {
  const char* name;
  double low;
  double high;  ///< Negative: F_s / 2.
  frequency_axis axis;
};

constexpr view_case VIEWS[] = {
    {"lin 0-Fs/2", 0.0, -1.0, frequency_axis::linear},
    {"lin 0-5 kHz", 0.0, 5000.0, frequency_axis::linear},
    {"log 10-Fs/2", 10.0, -1.0, frequency_axis::logarithmic},
};
constexpr double FREQUENCIES[] = {20.0,   50.0,   120.0,  440.0,
                                  1000.0, 3100.0, 7000.0, 10000.0};
constexpr float LEVELS[] = {-0.25F * AMPLITUDE, 0.0F, 0.25F * AMPLITUDE};

std::string where(double fs, const view_case& v, double f, float level,
                  slope edge) {
  char text[112];
  std::snprintf(text, sizeof text, "%s, Fs %.0f, %.0f Hz, nivel %.3f, %s",
                v.name, fs, f, static_cast<double>(level),
                edge == slope::rising ? "subida" : "bajada");
  return text;
}

// NFR-13 over the grid of cases.  As in the evaluation harness, 90 % of
// the cases must pass, not all: 20 Hz in the 0 to F_s/2 views leaves about
// 1.3 cycles in the window, and the image at -f_0 biases the phase (5 to
// 9 degrees measured; see the limitation in dsp/trigger_phase.h).
TEST(SpectrumPhase, PhaseAtTheTriggerInstant) {
  summary nfr13;
  std::size_t c = 0;
  for (const double fs : {44100.0, 48000.0, 96000.0}) {
    for (const view_case& v : VIEWS) {
      const double high = v.high < 0.0 ? fs / 2.0 : v.high;
      for (const double f : FREQUENCIES) {
        if (f > high) {
          continue;
        }
        const float level = LEVELS[c % 3];
        const slope edge = (c / 3) % 2 == 0 ? slope::rising : slope::falling;
        const auto s = triggered(v.low, high, v.axis, level, edge,
                                 spectrum_quantity::input);
        auto analyzer = make(fs, s);
        const auto frame =
            first_frame(*analyzer, fs, f, 0.4 + (0.7 * static_cast<double>(c)));
        ++c;
        ASSERT_TRUE(frame.has_value()) << where(fs, v, f, level, edge);
        ASSERT_TRUE(frame->phase_valid);
        const double error = std::abs(dsp::wrap_degrees(
            static_cast<double>(strongest(frame->points).phase) -
            crossing_phase(level, edge)));
        nfr13.add(error <= 5.0, error, where(fs, v, f, level, edge));
      }
    }
  }
  nfr13.print("NFR-13", "peor |error|", "grados");
  EXPECT_GE(static_cast<double>(nfr13.passed),
            0.9 * static_cast<double>(nfr13.cases));
}

TEST(SpectrumPhase, NoPhaseWithoutTrigger) {
  const double fs = 48000.0;
  auto s = triggered(0.0, 5000.0, frequency_axis::linear, 0.0F, slope::rising,
                     spectrum_quantity::both);
  s.trigger_mode = spectrum_trigger_mode::off;
  auto analyzer = make(fs, s);
  const auto frame = first_frame(*analyzer, fs, 1000.0, 0.4);
  ASSERT_TRUE(frame.has_value());
  EXPECT_FALSE(frame->phase_valid);
  EXPECT_FALSE(frame->triggered);
}

TEST(SpectrumPhase, BothChannelsReferToTheSameTrigger) {
  const double fs = 48000.0;
  const double f = 1000.0;
  const auto s = triggered(0.0, 5000.0, frequency_axis::linear, 0.0F,
                           slope::rising, spectrum_quantity::both);
  auto analyzer = make(fs, s);
  const auto frame = first_frame(*analyzer, fs, f, 0.4);
  ASSERT_TRUE(frame.has_value());
  EXPECT_TRUE(frame->phase_valid);
  ASSERT_EQ(frame->output_points.size(), frame->points.size());
  const double a = strongest(frame->points).phase;
  const double b = strongest(frame->output_points).phase;
  EXPECT_LT(std::abs(dsp::wrap_degrees(b - a)), 0.5) << "B = A";
}

TEST(SpectrumPhase, DelayOfBShowsAsAPhaseDifference) {
  const double fs = 48000.0;
  const double f = 1000.0;
  const std::size_t delay = 12;  // 90 degrees at 1 kHz
  const auto s = triggered(0.0, 5000.0, frequency_axis::linear, 0.0F,
                           slope::rising, spectrum_quantity::both);
  auto analyzer = make(fs, s);
  const auto frame = first_frame(*analyzer, fs, f, 0.4, delay);
  ASSERT_TRUE(frame.has_value());
  const double a = strongest(frame->points).phase;
  const double b = strongest(frame->output_points).phase;
  const double expected = -360.0 * f * static_cast<double>(delay) / fs;
  EXPECT_LT(std::abs(dsp::wrap_degrees(b - a - expected)), 1.0);
}

}  // namespace
