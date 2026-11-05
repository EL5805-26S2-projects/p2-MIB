/**
 * @file test_spsc_sample_queue.cpp
 * @brief Unit tests of the lossless single-producer single-consumer queue.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <span>
#include <thread>
#include <vector>

#include "core/spsc_sample_queue.h"

namespace {

using dsp::spsc_sample_queue;

TEST(SpscSampleQueueTest, PopOnEmptyReturnsZero) {
  spsc_sample_queue q(4);
  std::vector<float> dest(4);
  EXPECT_EQ(q.pop(dest), 0u);
}

TEST(SpscSampleQueueTest, PushThenPopKeepsOrder) {
  spsc_sample_queue q(4);
  const std::vector<float> x{1.0f, 2.0f, 3.0f};
  EXPECT_EQ(q.push(x), 3u);
  std::vector<float> dest(4, 0.0f);
  ASSERT_EQ(q.pop(dest), 3u);
  EXPECT_EQ(std::vector<float>(dest.begin(), dest.begin() + 3), x);
}

TEST(SpscSampleQueueTest, PushStopsAtCapacity) {
  // Boundary: a full queue never overwrites; the excess is refused.
  spsc_sample_queue q(3);
  EXPECT_EQ(q.push(std::vector<float>{1.0f, 2.0f, 3.0f, 4.0f, 5.0f}), 3u);
  EXPECT_EQ(q.push(std::vector<float>{6.0f}), 0u);
  std::vector<float> dest(5, 0.0f);
  ASSERT_EQ(q.pop(dest), 3u);
  EXPECT_EQ(dest[0], 1.0f);
  EXPECT_EQ(dest[2], 3.0f);
}

TEST(SpscSampleQueueTest, PopStopsAtDestinationSize) {
  spsc_sample_queue q(4);
  (void)q.push(std::vector<float>{1.0f, 2.0f, 3.0f});
  std::vector<float> dest(2);
  EXPECT_EQ(q.pop(dest), 2u);
  EXPECT_EQ(q.pop(dest), 1u);
  EXPECT_EQ(dest[0], 3.0f);
}

TEST(SpscSampleQueueTest, WrapsAroundCorrectly) {
  // Boundary: the write position crosses the end of the storage.
  spsc_sample_queue q(3);
  std::vector<float> dest(3);
  (void)q.push(std::vector<float>{1.0f, 2.0f});
  (void)q.pop(dest);
  EXPECT_EQ(q.push(std::vector<float>{3.0f, 4.0f, 5.0f}), 3u);
  ASSERT_EQ(q.pop(dest), 3u);
  EXPECT_EQ(dest, (std::vector<float>{3.0f, 4.0f, 5.0f}));
}

/// Samples moved by the concurrent test, and the size of each transfer.
constexpr std::size_t TOTAL = 200000;
constexpr std::size_t CHUNK = 64;

TEST(SpscSampleQueueTest, ConcurrentTransferIsLosslessAndOrdered) {
  spsc_sample_queue q(1024);

  std::thread producer([&q] {
    std::vector<float> chunk(CHUNK);
    std::size_t next = 0;
    while (next < TOTAL) {
      const std::size_t n = std::min(CHUNK, TOTAL - next);
      for (std::size_t i = 0; i < n; ++i) {
        chunk[i] = static_cast<float>(next + i);
      }
      next += q.push(std::span<const float>(chunk.data(), n));
    }
  });

  std::vector<float> received;
  received.reserve(TOTAL);
  std::vector<float> dest(CHUNK);
  while (received.size() < TOTAL) {
    const std::size_t n = q.pop(dest);
    received.insert(received.end(), dest.begin(), dest.begin() + n);
  }
  producer.join();

  bool ordered = true;
  for (std::size_t i = 0; i < TOTAL; ++i) {
    ordered = ordered && received[i] == static_cast<float>(i);
  }
  EXPECT_TRUE(ordered);
}

}  // namespace
