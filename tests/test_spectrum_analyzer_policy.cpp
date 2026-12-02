/* Pruebas de la política de tiempo del analizador: resolución objetivo,
 * ventana y avance en vistas lineales, logarítmicas y angostas, y
 * coherencia entre los campos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 2. Verificar que las reglas de M2-01 dan las
 * mismas ventanas que el prototipo (scripts/analizador/prototipo.py).
 *
 * Modificación: largo del historial.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #26, decisión 1: el historial alcanza para la ventana y el
 * avance de cualquier vista.
 */

#include <gtest/gtest.h>

#include <cstddef>

#include "dsp/analysis_window.h"
#include "dsp/frequency_grid.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace {

using dsp::frequency_grid;
using instruments::frequency_axis;
namespace policy = instruments::spectrum_analyzer_policy;

TEST(SpectrumAnalyzerPolicy, WideLinearViewUsesTheShortestWindow) {
  // δ = 20 Hz: ΔFr = 80 Hz, 3.5 / 80 = 43.75 ms < 62.5 ms.
  const frequency_grid grid{{1001, 0.0, 20000.0, frequency_axis::linear},
                            48000.0};
  const auto t = policy::timing_for(grid);
  EXPECT_DOUBLE_EQ(t.resolution, 80.0);
  EXPECT_EQ(t.window_length, 3000U);  // 62.5 ms at 48 kHz
  EXPECT_DOUBLE_EQ(t.window_seconds, 0.0625);
  EXPECT_EQ(t.hop_length, 750U);  // T / 4 = 15.625 ms
}

TEST(SpectrumAnalyzerPolicy, ResolutionFollowsTheSpacingAboveTheFloor) {
  // δ = 1 Hz: ΔFr = 4 Hz, T = 0.875 s.
  const frequency_grid grid{{1001, 1000.0, 2000.0, frequency_axis::linear},
                            48000.0};
  const auto t = policy::timing_for(grid);
  EXPECT_DOUBLE_EQ(t.resolution, 4.0);
  EXPECT_EQ(t.window_length, 42000U);
  EXPECT_EQ(t.hop_length, 2400U);  // capped at 50 ms
  EXPECT_DOUBLE_EQ(t.hop_seconds, 0.05);
}

TEST(SpectrumAnalyzerPolicy, FineViewsStopAtTwoHertz) {
  // δ = 0.02 Hz: ΔFr = 2 Hz, T = 1.75 s, the longest window.
  for (const double fs : {44100.0, 48000.0, 96000.0}) {
    const frequency_grid narrow{{1001, 990.0, 1010.0, frequency_axis::linear},
                                fs};
    const frequency_grid log{
        {2000, 10.0, fs / 2.0, frequency_axis::logarithmic}, fs};
    for (const auto* grid : {&narrow, &log}) {
      const auto t = policy::timing_for(*grid);
      EXPECT_DOUBLE_EQ(t.resolution, policy::MIN_RESOLUTION_HZ);
      EXPECT_NEAR(t.window_seconds, 1.75, 0.5 / fs) << fs;
      EXPECT_NEAR(t.hop_seconds, 0.05, 0.5 / fs) << fs;
    }
  }
}

TEST(SpectrumAnalyzerPolicy, FieldsAgreeWithEachOther) {
  for (const double fs : {8000.0, 44100.0, 48000.0, 96000.0, 192000.0}) {
    for (const std::size_t p : {2U, 100U, 1001U, 4000U}) {
      for (const auto axis :
           {frequency_axis::linear, frequency_axis::logarithmic}) {
        const frequency_grid grid{{p, 10.0, fs / 2.0, axis}, fs};
        const auto t = policy::timing_for(grid);
        EXPECT_GE(t.resolution, policy::MIN_RESOLUTION_HZ);
        EXPECT_GE(t.resolution,
                  policy::SPACINGS_PER_RESOLUTION * grid.min_spacing());
        EXPECT_GE(t.window_length, dsp::analysis_window::MIN_LENGTH);
        EXPECT_DOUBLE_EQ(t.window_seconds,
                         static_cast<double>(t.window_length) / fs);
        EXPECT_GE(t.window_seconds, policy::MIN_WINDOW_SECONDS - 0.5 / fs);
        // The window resolves the target (to half a sample).
        EXPECT_LE(
            dsp::analysis_window::resolution_of(t.window_seconds + 0.5 / fs),
            t.resolution * (1.0 + 1e-12));
        EXPECT_GE(t.hop_length, 1U);
        EXPECT_DOUBLE_EQ(t.hop_seconds, static_cast<double>(t.hop_length) / fs);
        EXPECT_LE(t.hop_seconds, policy::MAX_HOP_SECONDS + 0.5 / fs);
        EXPECT_LE(t.hop_seconds,
                  t.window_seconds / policy::HOPS_PER_WINDOW + 0.5 / fs);
        EXPECT_GE(policy::history_length(fs), t.window_length + t.hop_length);
      }
    }
  }
}

TEST(SpectrumAnalyzerPolicy, HistoryHoldsTheLongestWindowAndHop) {
  // 1.75 s plus 50 ms.
  EXPECT_EQ(policy::history_length(48000.0), 84000U + 2400U);
  EXPECT_EQ(policy::history_length(96000.0), 168000U + 4800U);
}

}  // namespace
