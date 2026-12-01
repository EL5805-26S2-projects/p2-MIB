/* Pruebas del mínimo y máximo por intervalo: cada muestra en un solo
 * intervalo, pulsos de una muestra visibles con cualquier ancho, índices de
 * los extremos y muestras faltantes.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar la base de NFR-5: ningún evento breve se pierde al
 * reducir muchas muestras a un pixel (M1-04).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dsp/bin_extrema.h"
#include "dsp/sample_history.h"

namespace {

/// Total number of samples counted over all bins.
std::size_t total_count(const std::vector<dsp::bin_extremum>& bins) {
  std::size_t total = 0;
  for (const auto& b : bins) {
    total += b.count;
  }
  return total;
}

}  // namespace

// Integer width: bins of 4 samples each, with their extremes and indices.
TEST(BinExtremaTest, IntegerWidth) {
  const std::vector<float> s{1, 5, 2, 3, -1, 0, 4, 2};
  std::vector<dsp::bin_extremum> bins(2);
  dsp::bin_extrema(s, 0.0, 4.0, bins);
  EXPECT_EQ(bins[0].count, 4u);
  EXPECT_FLOAT_EQ(bins[0].minimum, 1.0f);
  EXPECT_EQ(bins[0].min_index, 0);
  EXPECT_FLOAT_EQ(bins[0].maximum, 5.0f);
  EXPECT_EQ(bins[0].max_index, 1);
  EXPECT_FLOAT_EQ(bins[1].minimum, -1.0f);
  EXPECT_EQ(bins[1].min_index, 4);
  EXPECT_FLOAT_EQ(bins[1].maximum, 4.0f);
  EXPECT_EQ(bins[1].max_index, 6);
}

// Fractional width and start: every sample between the first and the last
// edge is counted exactly once (no gaps, no overlaps).
TEST(BinExtremaTest, EverySampleFallsInExactlyOneBin) {
  std::vector<float> s(10000);
  for (std::size_t i = 0; i < s.size(); ++i) {
    s[i] = static_cast<float>(i);
  }
  for (double width : {1.0, 1.37, 2.5, 7.77, 60.0, 333.3}) {
    const double first = 12.6;
    const auto bins_count = static_cast<std::size_t>((9000.0 - first) / width);
    std::vector<dsp::bin_extremum> bins(bins_count);
    dsp::bin_extrema(s, first, width, bins);
    const double last_edge = first + bins_count * width;
    const auto expected =
        static_cast<std::size_t>(std::ceil(last_edge) - std::ceil(first));
    EXPECT_EQ(total_count(bins), expected) << "width = " << width;
    // Consecutive bins continue each other: the ramp makes the maximum of
    // one bin exactly one less than the minimum of the next.
    for (std::size_t k = 1; k < bins.size(); ++k) {
      if (!bins[k].empty() && !bins[k - 1].empty()) {
        EXPECT_FLOAT_EQ(bins[k].minimum, bins[k - 1].maximum + 1.0f);
      }
    }
  }
}

// NFR-5 core: a pulse of one sample on a flat signal shows up as the
// maximum of some bin with its full height, for any width and position.
TEST(BinExtremaTest, AOneSamplePulseIsNeverLost) {
  std::vector<float> s(50000, 0.0f);
  const std::size_t pulse = 31337;
  s[pulse] = 0.8f;
  for (double width : {1.0, 3.3, 10.0, 47.9, 480.0, 4800.0}) {
    for (double first : {0.0, 0.25, 0.5, 0.99}) {
      const auto n = static_cast<std::size_t>((s.size() - 1 - first) / width);
      std::vector<dsp::bin_extremum> bins(n);
      dsp::bin_extrema(s, first, width, bins);
      float highest = 0.0f;
      for (const auto& b : bins) {
        highest = std::max(highest, b.maximum);
      }
      EXPECT_FLOAT_EQ(highest, 0.8f)
          << "width = " << width << ", first = " << first;
    }
  }
}

// Bins narrower than one sample: some hold one sample, others none.
TEST(BinExtremaTest, NarrowBinsMayBeEmpty) {
  const std::vector<float> s{1, 2, 3};
  std::vector<dsp::bin_extremum> bins(6);
  dsp::bin_extrema(s, 0.0, 0.5, bins);  // edges 0, 0.5, 1, 1.5, ...
  EXPECT_EQ(bins[0].count, 1u);         // sample 0
  EXPECT_TRUE(bins[1].empty());         // (0.5, 1): no integer index
  EXPECT_EQ(bins[2].count, 1u);         // sample 1
  EXPECT_EQ(total_count(bins), 3u);
}

// Samples that do not exist (before the start or after the end) are left
// out; a bin entirely outside comes out empty.
TEST(BinExtremaTest, MissingSamplesAreLeftOut) {
  const std::vector<float> s{4, 6, 8};
  std::vector<dsp::bin_extremum> bins(3);
  dsp::bin_extrema(s, -2.0, 2.0, bins);  // bins [-2,0), [0,2), [2,4)
  EXPECT_TRUE(bins[0].empty());
  EXPECT_EQ(bins[1].count, 2u);
  EXPECT_EQ(bins[2].count, 1u);
  EXPECT_FLOAT_EQ(bins[2].maximum, 8.0f);
}

// A non-positive width gives empty bins instead of an endless loop.
TEST(BinExtremaTest, NonPositiveWidthGivesEmptyBins) {
  const std::vector<float> s{1, 2, 3};
  std::vector<dsp::bin_extremum> bins(2);
  dsp::bin_extrema(s, 0.0, 0.0, bins);
  EXPECT_TRUE(bins[0].empty());
  EXPECT_TRUE(bins[1].empty());
}

// With a history the bins use absolute indices and leave out the samples
// already overwritten.
TEST(BinExtremaTest, WorksOnASampleHistory) {
  dsp::sample_history history(16);
  std::vector<float> s(40);
  for (std::size_t i = 0; i < s.size(); ++i) {
    s[i] = static_cast<float>(i);
  }
  history.push(s);  // available: [24, 40)
  std::vector<dsp::bin_extremum> bins(2);
  dsp::bin_extrema(history, 20.0, 8.0, bins);  // [20, 28), [28, 36)
  EXPECT_EQ(bins[0].count, 4u);                // 24..27 only
  EXPECT_FLOAT_EQ(bins[0].minimum, 24.0f);
  EXPECT_EQ(bins[0].min_index, 24);
  EXPECT_FLOAT_EQ(bins[1].maximum, 35.0f);
}
