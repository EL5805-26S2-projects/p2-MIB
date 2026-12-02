/* Pruebas del historial circular de muestras: capacidad, índices absolutos,
 * vuelta del búfer, lectura sin copias y recuperación de los últimos 10 s
 * con varias frecuencias de muestreo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que cualquier tramo reciente se lee completo y en
 * orden, sin depender de una Fs fija (M1-01, CON-6).
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dsp/sample_history.h"

namespace {

using index_type = dsp::sample_history::index_type;

/// Value stored for absolute index n.  Every index gets a different value
/// (up to 100000), so a sample read from the wrong slot is detected.
float value_of(index_type n) {
  return static_cast<float>(n % 100000) + 0.5f;
}

/// Pushes the samples with index [first, first + count) in blocks of
/// @p block samples.
void push_ramp(dsp::sample_history& history, index_type first,
               std::size_t count, std::size_t block) {
  std::vector<float> chunk;
  std::size_t done = 0;
  while (done < count) {
    const std::size_t n = std::min(block, count - done);
    chunk.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      chunk[i] = value_of(first + static_cast<index_type>(done + i));
    }
    history.push(chunk);
    done += n;
  }
}

}  // namespace

// A default history has no storage and no samples, and only the empty
// range at index 0 is "available".
TEST(SampleHistoryTest, StartsEmptyWithoutCapacity) {
  dsp::sample_history history;
  EXPECT_EQ(history.capacity(), 0u);
  EXPECT_EQ(history.size(), 0u);
  EXPECT_EQ(history.begin_index(), 0);
  EXPECT_EQ(history.end_index(), 0);
  EXPECT_TRUE(history.contains(0, 0));
  EXPECT_FALSE(history.contains(0, 1));
}

// reserve() gives the smallest power of two not below the request, and
// reserve(0) frees the storage.
TEST(SampleHistoryTest, RoundsTheCapacityUpToAPowerOfTwo) {
  dsp::sample_history history(1000);
  EXPECT_EQ(history.capacity(), 1024u);
  history.reserve(1024);
  EXPECT_EQ(history.capacity(), 1024u);
  history.reserve(1);
  EXPECT_EQ(history.capacity(), 1u);
  history.reserve(0);
  EXPECT_EQ(history.capacity(), 0u);
}

// While fewer than capacity() samples have arrived, all of them are kept
// with indices starting at 0.
TEST(SampleHistoryTest, KeepsEverySampleBeforeTheBufferFills) {
  dsp::sample_history history(64);
  push_ramp(history, 0, 40, 7);
  EXPECT_EQ(history.size(), 40u);
  EXPECT_EQ(history.begin_index(), 0);
  EXPECT_EQ(history.end_index(), 40);
  for (index_type n = 0; n < 40; ++n) {
    EXPECT_FLOAT_EQ(history.at(n), value_of(n)) << "n = " << n;
  }
}

// After several laps of the ring, exactly the newest capacity() samples
// remain, each one readable by its absolute index.
TEST(SampleHistoryTest, KeepsTheLastCapacitySamplesAfterWrapping) {
  dsp::sample_history history(64);
  // 3.5 laps of the storage in blocks that do not divide the capacity.
  push_ramp(history, 0, 64 * 3 + 32, 13);
  EXPECT_EQ(history.size(), 64u);
  EXPECT_EQ(history.end_index(), 64 * 3 + 32);
  EXPECT_EQ(history.begin_index(), 64 * 2 + 32);
  for (index_type n = history.begin_index(); n < history.end_index(); ++n) {
    EXPECT_FLOAT_EQ(history.at(n), value_of(n)) << "n = " << n;
  }
}

// A single block longer than the ring keeps only its last capacity()
// samples, but end_index() advances by the whole block.
TEST(SampleHistoryTest, ABlockLongerThanTheCapacityKeepsItsTail) {
  dsp::sample_history history(16);
  push_ramp(history, 0, 5, 5);
  push_ramp(history, 5, 50, 50);
  EXPECT_EQ(history.end_index(), 55);
  EXPECT_EQ(history.begin_index(), 39);
  for (index_type n = 39; n < 55; ++n) {
    EXPECT_FLOAT_EQ(history.at(n), value_of(n)) << "n = " << n;
  }
}

// contains() accepts ranges inside [begin_index(), end_index()] and
// rejects overwritten, future and negative indices.
TEST(SampleHistoryTest, ContainsOnlyTheAvailableRange) {
  dsp::sample_history history(32);
  push_ramp(history, 0, 100, 9);  // available: [68, 100)
  EXPECT_TRUE(history.contains(68, 32));
  EXPECT_TRUE(history.contains(90, 10));
  EXPECT_TRUE(history.contains(100, 0));
  EXPECT_FALSE(history.contains(67, 1));   // already overwritten
  EXPECT_FALSE(history.contains(95, 6));   // not pushed yet
  EXPECT_FALSE(history.contains(101, 0));  // beyond the newest sample
  EXPECT_FALSE(history.contains(-1, 1));
}

// A range that crosses the end of the storage comes back in two pieces
// that, joined, hold the samples in order.
TEST(SampleHistoryTest, ViewSplitsARangeThatWrapsAround) {
  dsp::sample_history history(16);
  push_ramp(history, 0, 40, 40);  // available: [24, 40), slot of 24 is 8
  const auto parts = history.view(26, 12);
  ASSERT_EQ(parts.size(), 12u);
  EXPECT_EQ(parts.first.size(), 6u);   // slots 10..15
  EXPECT_EQ(parts.second.size(), 6u);  // slots 0..5
  std::vector<float> joined(parts.first.begin(), parts.first.end());
  joined.insert(joined.end(), parts.second.begin(), parts.second.end());
  for (std::size_t i = 0; i < joined.size(); ++i) {
    EXPECT_FLOAT_EQ(joined[i], value_of(26 + static_cast<index_type>(i)));
  }
}

// view() of an overwritten, future or empty range returns no samples.
TEST(SampleHistoryTest, ViewOfAnUnavailableRangeIsEmpty) {
  dsp::sample_history history(16);
  push_ramp(history, 0, 40, 40);
  EXPECT_EQ(history.view(10, 4).size(), 0u);
  EXPECT_EQ(history.view(38, 4).size(), 0u);
  EXPECT_EQ(history.view(30, 0).size(), 0u);
}

// copy() writes an available range in order, and a failed copy does not
// touch the destination.
TEST(SampleHistoryTest, CopyReadsInOrderOrLeavesTheOutputUntouched) {
  dsp::sample_history history(16);
  push_ramp(history, 0, 40, 3);
  std::vector<float> out(10, -1.0f);
  ASSERT_TRUE(history.copy(28, out));
  for (std::size_t i = 0; i < out.size(); ++i) {
    EXPECT_FLOAT_EQ(out[i], value_of(28 + static_cast<index_type>(i)));
  }
  std::vector<float> untouched(10, -1.0f);
  EXPECT_FALSE(history.copy(20, untouched));
  EXPECT_TRUE(std::all_of(untouched.begin(), untouched.end(),
                          [](float v) { return v == -1.0f; }));
}

// clear() restarts the indices at 0 without freeing the storage.
TEST(SampleHistoryTest, ClearRestartsTheIndicesAndKeepsTheStorage) {
  dsp::sample_history history(16);
  push_ramp(history, 0, 40, 40);
  history.clear();
  EXPECT_EQ(history.capacity(), 16u);
  EXPECT_EQ(history.size(), 0u);
  EXPECT_EQ(history.end_index(), 0);
  push_ramp(history, 0, 5, 5);
  EXPECT_EQ(history.begin_index(), 0);
  EXPECT_FLOAT_EQ(history.at(4), value_of(4));
}

// Without storage, push() only advances the time (end_index()).
TEST(SampleHistoryTest, WithoutStorageOnlyTheIndexAdvances) {
  dsp::sample_history history;
  push_ramp(history, 0, 10, 10);
  EXPECT_EQ(history.end_index(), 10);
  EXPECT_EQ(history.size(), 0u);
  EXPECT_FALSE(history.contains(9, 1));
}

// The oscilloscope sizes the history as ceil(10 s * F_s); whatever the rate,
// every sample of the last 10 s must come back (M1-01, CON-6).
class SampleHistoryRateTest : public ::testing::TestWithParam<double> {};

// With each sampling rate of the list, after 12 s of signal the last 10 s
// can be copied complete and in order.
TEST_P(SampleHistoryRateTest, RecoversTheLastTenSeconds) {
  const double fs = GetParam();
  const auto ten_seconds = static_cast<std::size_t>(std::ceil(10.0 * fs));
  dsp::sample_history history(ten_seconds);
  ASSERT_GE(history.capacity(), ten_seconds);

  // 12 s of signal in blocks of a typical audio period.
  const auto total = static_cast<std::size_t>(std::ceil(12.0 * fs));
  push_ramp(history, 0, total, 1024);

  const index_type first =
      history.end_index() - static_cast<index_type>(ten_seconds);
  ASSERT_TRUE(history.contains(first, ten_seconds));
  std::vector<float> out(ten_seconds);
  ASSERT_TRUE(history.copy(first, out));
  for (std::size_t i = 0; i < out.size(); i += 997) {
    ASSERT_FLOAT_EQ(out[i], value_of(first + static_cast<index_type>(i)))
        << "i = " << i;
  }
  EXPECT_FLOAT_EQ(out.back(), value_of(history.end_index() - 1));
}

INSTANTIATE_TEST_SUITE_P(SampleRates, SampleHistoryRateTest,
                         ::testing::Values(8000.0, 22050.0, 44100.0, 48000.0,
                                           96000.0, 192000.0));
