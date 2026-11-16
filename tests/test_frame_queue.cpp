/* Pruebas de la cola de cuadros {A, B}: orden, alineación, rechazo de
 * bloques completos y uso concurrente productor/consumidor (NFR-2).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que ningún push parcial desalinee los canales.
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <thread>
#include <vector>

#include "acquisition/frame_queue.h"

namespace {

/// Fills a with n0, n0+1, ... and b with the negated values, so any shift
/// between the channels or any lost frame shows up.
void fill_ramp(std::vector<float>& a, std::vector<float>& b, std::size_t n0) {
  for (std::size_t i = 0; i < a.size(); ++i) {
    a[i] = static_cast<float>(n0 + i);
    b[i] = -static_cast<float>(n0 + i);
  }
}

}  // namespace

TEST(FrameQueueTest, StartsEmptyWithoutCapacity) {
  acquisition::frame_queue queue;
  EXPECT_EQ(queue.capacity(), 0u);
  EXPECT_EQ(queue.size(), 0u);
  std::vector<float> a(4);
  std::vector<float> b(4);
  EXPECT_FALSE(queue.push(a, b));
  EXPECT_EQ(queue.pop(a, b), 0u);
}

TEST(FrameQueueTest, PopsFramesInOrderAndAligned) {
  acquisition::frame_queue queue(16);
  std::vector<float> a(10);
  std::vector<float> b(10);
  fill_ramp(a, b, 0);
  ASSERT_TRUE(queue.push(a, b));
  EXPECT_EQ(queue.size(), 10u);

  std::vector<float> out_a(10);
  std::vector<float> out_b(10);
  ASSERT_EQ(queue.pop(out_a, out_b), 10u);
  EXPECT_EQ(out_a, a);
  EXPECT_EQ(out_b, b);
  EXPECT_EQ(queue.size(), 0u);
}

TEST(FrameQueueTest, RejectsTheWholeBlockWhenItDoesNotFit) {
  acquisition::frame_queue queue(8);
  std::vector<float> a(6);
  std::vector<float> b(6);
  fill_ramp(a, b, 0);
  ASSERT_TRUE(queue.push(a, b));
  // Only 2 frames are free: nothing of the next block may enter.
  EXPECT_FALSE(queue.push(a, b));
  EXPECT_EQ(queue.size(), 6u);
  EXPECT_EQ(queue.dropped_frames(), 6u);
}

TEST(FrameQueueTest, RejectsChannelsOfDifferentLength) {
  acquisition::frame_queue queue(8);
  std::vector<float> a(4);
  std::vector<float> b(3);
  EXPECT_FALSE(queue.push(a, b));
  EXPECT_EQ(queue.size(), 0u);
  EXPECT_EQ(queue.dropped_frames(), 4u);
}

TEST(FrameQueueTest, WrapsAroundTheEndOfTheRing) {
  acquisition::frame_queue queue(7);
  std::vector<float> a(5);
  std::vector<float> b(5);
  std::vector<float> out_a(5);
  std::vector<float> out_b(5);
  for (std::size_t round = 0; round < 10; ++round) {
    fill_ramp(a, b, round * 5);
    ASSERT_TRUE(queue.push(a, b));
    ASSERT_EQ(queue.pop(out_a, out_b), 5u);
    ASSERT_EQ(out_a, a) << "round " << round;
    ASSERT_EQ(out_b, b) << "round " << round;
  }
}

TEST(FrameQueueTest, PopsAtMostTheRequestedFrames) {
  acquisition::frame_queue queue(16);
  std::vector<float> a(10);
  std::vector<float> b(10);
  fill_ramp(a, b, 0);
  ASSERT_TRUE(queue.push(a, b));
  std::vector<float> out_a(4);
  std::vector<float> out_b(4);
  EXPECT_EQ(queue.pop(out_a, out_b), 4u);
  EXPECT_EQ(out_a[3], 3.0f);
  EXPECT_EQ(queue.size(), 6u);
}

TEST(FrameQueueTest, ConcurrentProducerAndConsumerLoseNothing) {
  constexpr std::size_t kBlock = 64;
  constexpr std::size_t kBlocks = 4000;
  acquisition::frame_queue queue(kBlock * 64);

  std::thread producer([&queue] {
    std::vector<float> a(kBlock);
    std::vector<float> b(kBlock);
    for (std::size_t k = 0; k < kBlocks; ++k) {
      fill_ramp(a, b, k * kBlock);
      while (!queue.push(a, b)) {
        std::this_thread::yield();  // only the test retries; audio drops
      }
    }
  });

  std::vector<float> out_a(100);
  std::vector<float> out_b(100);
  std::size_t expected = 0;
  bool aligned = true;
  while (expected < kBlock * kBlocks) {
    const std::size_t n = queue.pop(out_a, out_b);
    for (std::size_t i = 0; i < n; ++i) {
      aligned = aligned && out_a[i] == static_cast<float>(expected) &&
                out_b[i] == -static_cast<float>(expected);
      ++expected;
    }
  }
  producer.join();
  EXPECT_TRUE(aligned);
  EXPECT_EQ(queue.size(), 0u);
}