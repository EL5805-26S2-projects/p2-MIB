/* Pruebas del búfer triple: semántica de "último valor", lectura sin
 * novedades, valores intermedios descartados y uso concurrente de un
 * escritor y un lector sin mezclar valores.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar el intercambio sin mutex entre el hilo de los
 * instrumentos y la GUI (M1-07): el lector nunca ve un valor a medio
 * escribir y siempre avanza al más reciente.
 */

#include <gtest/gtest.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

#include "app/triple_buffer.h"

// Before anything is published the reader has nothing new and holds the
// initial value.
TEST(TripleBufferTest, StartsWithoutNews) {
  app::triple_buffer<int> b(7);
  EXPECT_FALSE(b.has_new());
  EXPECT_FALSE(b.update());
  EXPECT_EQ(b.read_buffer(), 7);
}

// A published value is taken once by update(); the next update() has
// nothing new and the value stays.
TEST(TripleBufferTest, ReadsEachPublishedValueOnce) {
  app::triple_buffer<int> b;
  b.write(42);
  EXPECT_TRUE(b.has_new());
  EXPECT_TRUE(b.update());
  EXPECT_EQ(b.read_buffer(), 42);
  EXPECT_FALSE(b.update());
  EXPECT_EQ(b.read_buffer(), 42);
}

// Several values published between two reads: only the newest arrives.
TEST(TripleBufferTest, SkipsToTheNewestValue) {
  app::triple_buffer<int> b;
  for (int v = 1; v <= 5; ++v) {
    b.write(v);
  }
  EXPECT_TRUE(b.update());
  EXPECT_EQ(b.read_buffer(), 5);
}

// write_buffer() + publish() works like write(), filling the slot in place.
TEST(TripleBufferTest, FillsTheBackSlotInPlace) {
  app::triple_buffer<std::vector<int>> b;
  auto& slot = b.write_buffer();
  slot.assign({1, 2, 3});
  b.publish();
  ASSERT_TRUE(b.update());
  EXPECT_EQ(b.read_buffer(), (std::vector<int>{1, 2, 3}));
}

// One writer and one reader on two threads: every value the reader sees is
// complete (all its elements equal) and the sequence never goes back.
TEST(TripleBufferTest, ConcurrentWriterAndReaderNeverMixValues) {
  struct payload {
    std::uint64_t sequence = 0;
    std::array<std::uint64_t, 64> copies{};
  };
  app::triple_buffer<payload> b;
  std::atomic<bool> done{false};
  constexpr std::uint64_t LAST = 200000;

  std::thread writer([&] {
    for (std::uint64_t s = 1; s <= LAST; ++s) {
      payload& p = b.write_buffer();
      p.sequence = s;
      p.copies.fill(s);
      b.publish();
    }
    done.store(true, std::memory_order_release);
  });

  std::uint64_t last_seen = 0;
  std::size_t torn = 0;
  std::size_t backwards = 0;
  while (true) {
    const bool finished = done.load(std::memory_order_acquire);
    if (b.update()) {
      const payload& p = b.read_buffer();
      for (const auto c : p.copies) {
        torn += c != p.sequence ? 1 : 0;
      }
      backwards += p.sequence < last_seen ? 1 : 0;
      last_seen = p.sequence;
    }
    if (finished && !b.has_new()) {
      break;
    }
  }
  writer.join();
  EXPECT_EQ(torn, 0u);
  EXPECT_EQ(backwards, 0u);
  EXPECT_EQ(last_seen, LAST);  // the reader ends on the newest value
}
