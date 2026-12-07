/* Pruebas del seguimiento de excursión: mínimo, máximo y pico a pico en
 * una ventana deslizante por segmentos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que la histéresis adaptativa y la autoescala
 * reciben la excursión de la señal reciente, y que los extremos viejos
 * salen de la ventana (M1-02, M1-06).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <vector>

#include "dsp/excursion_tracker.h"

// Without reserve() (or with a window of 0) the tracker is disabled and
// reports an empty window with extremes 0.
TEST(ExcursionTrackerTest, DisabledTrackerReportsZero) {
  dsp::excursion_tracker t;
  EXPECT_FALSE(t.push(0.7f));
  EXPECT_TRUE(t.empty());
  EXPECT_FLOAT_EQ(t.peak_to_peak(), 0.0f);
  t.reserve(0);
  EXPECT_EQ(t.window(), 0u);
}

// The segment length is the ceiling of window / segments, so the segments
// cover at least the requested window.
TEST(ExcursionTrackerTest, SegmentsCoverTheRequestedWindow) {
  dsp::excursion_tracker t;
  t.reserve(4800, 16);
  EXPECT_EQ(t.segment_length(), 300u);
  EXPECT_EQ(t.window(), 4800u);
  t.reserve(100, 16);
  EXPECT_EQ(t.segment_length(), 7u);  // ceil(100 / 16)
  EXPECT_GE(t.window(), 100u);
}

// The current, still incomplete segment already counts in the extremes.
TEST(ExcursionTrackerTest, ThePartialSegmentCounts) {
  dsp::excursion_tracker t;
  t.reserve(40, 4);  // segments of 10 samples
  const std::vector<float> s{0.1f, -0.3f, 0.5f};
  t.push(s);
  EXPECT_FALSE(t.empty());
  EXPECT_FLOAT_EQ(t.minimum(), -0.3f);
  EXPECT_FLOAT_EQ(t.maximum(), 0.5f);
  EXPECT_FLOAT_EQ(t.peak_to_peak(), 0.8f);
}

// push() reports exactly when a segment closes: every segment_length()
// samples.
TEST(ExcursionTrackerTest, ReportsWhenASegmentCloses) {
  dsp::excursion_tracker t;
  t.reserve(40, 4);
  int closed = 0;
  for (int n = 0; n < 35; ++n) {
    closed += t.push(0.0f) ? 1 : 0;
  }
  EXPECT_EQ(closed, 3);
}

// A large peak leaves the window once more than S complete segments have
// passed after it, and the extremes then describe only the new signal.
TEST(ExcursionTrackerTest, OldPeaksLeaveTheWindow) {
  dsp::excursion_tracker t;
  t.reserve(40, 4);  // window of 4 segments of 10 samples
  t.push(0.9f);      // big peak in the first segment
  for (int n = 1; n < 10; ++n) {
    t.push(0.1f);
  }
  EXPECT_FLOAT_EQ(t.maximum(), 0.9f);
  // Four more complete segments push the first one out of the ring.
  for (int n = 0; n < 40; ++n) {
    t.push(0.2f * ((n % 2 == 0) ? 1.0f : -1.0f));
  }
  EXPECT_FLOAT_EQ(t.maximum(), 0.2f);
  EXPECT_FLOAT_EQ(t.minimum(), -0.2f);
}

// Non-finite samples are ignored: they neither become extremes nor make
// the window non-empty.
TEST(ExcursionTrackerTest, IgnoresNonFiniteSamples) {
  dsp::excursion_tracker t;
  t.reserve(40, 4);
  t.push(std::nanf(""));
  t.push(INFINITY);
  EXPECT_TRUE(t.empty());
  t.push(-0.25f);
  EXPECT_FLOAT_EQ(t.minimum(), -0.25f);
  EXPECT_FLOAT_EQ(t.maximum(), -0.25f);
}

// clear() forgets every sample but keeps the window.
TEST(ExcursionTrackerTest, ClearForgetsTheSignal) {
  dsp::excursion_tracker t;
  t.reserve(40, 4);
  for (int n = 0; n < 25; ++n) {
    t.push(1.0f);
  }
  t.clear();
  EXPECT_TRUE(t.empty());
  EXPECT_EQ(t.window(), 40u);
}

// For a sine, the peak-to-peak over a window longer than one period is
// twice its amplitude.
TEST(ExcursionTrackerTest, PeakToPeakOfASine) {
  dsp::excursion_tracker t;
  t.reserve(4800);  // 0.1 s at 48 kHz
  for (int n = 0; n < 9600; ++n) {
    t.push(0.3f * std::sin(2.0f * 3.14159265f * 100.0f * n / 48000.0f));
  }
  EXPECT_NEAR(t.peak_to_peak(), 0.6f, 1e-3f);
}
