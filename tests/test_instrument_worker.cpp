/* Pruebas del hilo de los instrumentos con instrumentos de prueba que
 * registran lo que reciben.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que los tres instrumentos reciben todas las
 * muestras de A y B, en orden y alineadas, fuera del hilo productor.
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <thread>
#include <vector>

#include "acquisition/frame_queue.h"
#include "app/instrument_worker.h"

namespace {

constexpr double SAMPLE_RATE = 48000.0;

/// What a fake instrument saw.
struct record {
  double sample_rate = 0.0;
  std::vector<float> a;
  std::vector<float> b;
  std::size_t renders = 0;
};

void append(record& r, std::span<const float> a, std::span<const float> b) {
  r.a.insert(r.a.end(), a.begin(), a.end());
  r.b.insert(r.b.end(), b.begin(), b.end());
}

class fake_scope final : public instruments::oscilloscope {
 public:
  explicit fake_scope(record& r) : r_(r) {}
  void prepare(double fs) override {
    r_.sample_rate = fs;
  }
  void configure(const instruments::scope_settings& /*s*/) override {}
  void push(std::span<const float> a, std::span<const float> b) override {
    append(r_, a, b);
  }
  bool render(instruments::scope_frame& /*f*/) override {
    ++r_.renders;
    return false;
  }
  instruments::scope_settings autoscale() override {
    return {};
  }
  void rearm() override {}

 private:
  record& r_;
};

class fake_analyzer final : public instruments::spectrum_analyzer {
 public:
  explicit fake_analyzer(record& r) : r_(r) {}
  void prepare(double fs) override {
    r_.sample_rate = fs;
  }
  void configure(const instruments::spectrum_settings& /*s*/) override {}
  void push(std::span<const float> a, std::span<const float> b) override {
    append(r_, a, b);
  }
  bool render(instruments::spectrum_frame& /*f*/) override {
    ++r_.renders;
    return false;
  }
  void rearm() override {}

 private:
  record& r_;
};

class fake_spectrogram final : public instruments::spectrogram {
 public:
  explicit fake_spectrogram(record& r) : r_(r) {}
  void prepare(double fs) override {
    r_.sample_rate = fs;
  }
  void configure(const instruments::spectrogram_settings& /*s*/) override {}
  void push(std::span<const float> a, std::span<const float> b) override {
    append(r_, a, b);
  }
  std::size_t render(std::vector<instruments::spectrogram_column>& c) override {
    ++r_.renders;
    c.clear();
    return 0;
  }
  double resolution_of(double tw) const override {
    return 1.0 / tw;
  }
  double window_of(double hz) const override {
    return 1.0 / hz;
  }

 private:
  record& r_;
};

app::instrument_set fakes(record& scope, record& analyzer,
                          record& spectrogram) {
  return {std::make_unique<fake_scope>(scope),
          std::make_unique<fake_analyzer>(analyzer),
          std::make_unique<fake_spectrogram>(spectrogram)};
}

/// Waits until @p worker has delivered @p frames, at most two seconds.
bool wait_for(const app::instrument_worker& worker, std::size_t frames) {
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (worker.processed_frames() < frames) {
    if (std::chrono::steady_clock::now() > deadline) {
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return true;
}

}  // namespace

TEST(InstrumentWorkerTest, RejectsMissingParts) {
  record r;
  auto queue = std::make_shared<acquisition::frame_queue>(16);
  EXPECT_THROW(app::instrument_worker(nullptr, fakes(r, r, r)),
               std::invalid_argument);
  EXPECT_THROW(app::instrument_worker(queue, app::instrument_set{}),
               std::invalid_argument);
  EXPECT_THROW(app::instrument_worker(queue, fakes(r, r, r), 0),
               std::invalid_argument);
}

TEST(InstrumentWorkerTest, EveryInstrumentGetsAllFramesInOrder) {
  constexpr std::size_t kBlock = 100;
  constexpr std::size_t kBlocks = 50;
  auto queue = std::make_shared<acquisition::frame_queue>(kBlock * kBlocks);
  std::vector<float> a(kBlock);
  std::vector<float> b(kBlock);
  for (std::size_t k = 0; k < kBlocks; ++k) {
    for (std::size_t i = 0; i < kBlock; ++i) {
      a[i] = static_cast<float>(k * kBlock + i);
      b[i] = -a[i];
    }
    ASSERT_TRUE(queue->push(a, b));
  }

  record scope;
  record analyzer;
  record spectrogram;
  {
    app::instrument_worker worker(queue, fakes(scope, analyzer, spectrogram),
                                  256);
    worker.start(SAMPLE_RATE);
    EXPECT_TRUE(worker.running());
    ASSERT_TRUE(wait_for(worker, kBlock * kBlocks));
    worker.stop();
    EXPECT_FALSE(worker.running());
  }

  for (const record* r : {&scope, &analyzer, &spectrogram}) {
    EXPECT_EQ(r->sample_rate, SAMPLE_RATE);
    ASSERT_EQ(r->a.size(), kBlock * kBlocks);
    ASSERT_EQ(r->b.size(), kBlock * kBlocks);
    for (std::size_t n = 0; n < r->a.size(); ++n) {
      ASSERT_EQ(r->a[n], static_cast<float>(n)) << "n=" << n;
      ASSERT_EQ(r->b[n], -static_cast<float>(n)) << "n=" << n;
    }
    EXPECT_GT(r->renders, 0u);
  }
}

TEST(InstrumentWorkerTest, KeepsUpWithAConcurrentProducer) {
  constexpr std::size_t kBlock = 64;
  constexpr std::size_t kBlocks = 2000;
  auto queue = std::make_shared<acquisition::frame_queue>(kBlock * 16);
  record scope;
  record analyzer;
  record spectrogram;
  app::instrument_worker worker(queue, fakes(scope, analyzer, spectrogram));
  worker.start(SAMPLE_RATE);

  std::vector<float> a(kBlock);
  std::vector<float> b(kBlock);
  for (std::size_t k = 0; k < kBlocks; ++k) {
    for (std::size_t i = 0; i < kBlock; ++i) {
      a[i] = static_cast<float>(k * kBlock + i);
      b[i] = -a[i];
    }
    while (!queue->push(a, b)) {
      std::this_thread::yield();
    }
  }
  ASSERT_TRUE(wait_for(worker, kBlock * kBlocks));
  worker.stop();

  ASSERT_EQ(scope.a.size(), kBlock * kBlocks);
  for (std::size_t n = 0; n < scope.a.size(); ++n) {
    ASSERT_EQ(scope.a[n], static_cast<float>(n)) << "n=" << n;
    ASSERT_EQ(scope.b[n], -static_cast<float>(n)) << "n=" << n;
  }
}