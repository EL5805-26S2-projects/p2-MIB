/* Pruebas del enlace genérico entre la GUI y un instrumento: ajustes y
 * cuadros más recientes, rearme una sola vez, y uso desde dos hilos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), decisión 5: probar sin Qt la comunicación de la
 * GUI con el analizador, también a través del hilo de los instrumentos.
 */

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

#include "acquisition/frame_queue.h"
#include "app/instrument_worker.h"
#include "app/spectrum_link.h"
#include "instruments/factory.h"

namespace {

using app::spectrum_link;
using instruments::spectrum_frame;
using instruments::spectrum_quantity;
using instruments::spectrum_settings;

TEST(InstrumentLink, NothingBeforeTheFirstRequest) {
  spectrum_link link;
  spectrum_settings s;
  EXPECT_FALSE(link.take_settings(s));
  EXPECT_FALSE(link.take_rearm());
  EXPECT_FALSE(link.update_frame());
}

TEST(InstrumentLink, TheNewestSettingsWin) {
  spectrum_link link;
  spectrum_settings s;
  s.width = 300;
  link.request_settings(s);
  s.width = 700;
  s.quantity = spectrum_quantity::both;
  link.request_settings(s);
  spectrum_settings taken;
  ASSERT_TRUE(link.take_settings(taken));
  EXPECT_EQ(taken.width, 700U);
  EXPECT_EQ(taken.quantity, spectrum_quantity::both);
  EXPECT_FALSE(link.take_settings(taken)) << "taken only once";
}

TEST(InstrumentLink, RearmRunsOnce) {
  spectrum_link link;
  link.request_rearm();
  link.request_rearm();
  EXPECT_TRUE(link.take_rearm());
  EXPECT_FALSE(link.take_rearm());
}

TEST(InstrumentLink, PublishedFramesReachTheGui) {
  spectrum_link link;
  link.frame_slot().points.assign(3, {100.0, 0.5F, 0.0F});
  link.publish_frame();
  ASSERT_TRUE(link.update_frame());
  EXPECT_EQ(link.frame().points.size(), 3U);
  EXPECT_FALSE(link.update_frame()) << "no new frame";
}

// One writer and one reader thread: the reader only sees complete frames
// (all points of a frame carry the same value), in increasing order.
TEST(InstrumentLink, FramesAreCompleteAcrossThreads) {
  spectrum_link link;
  constexpr int FRAMES = 2000;
  constexpr std::size_t POINTS = 256;
  std::atomic<bool> done{false};
  std::thread writer([&] {
    for (int i = 1; i <= FRAMES; ++i) {
      auto& f = link.frame_slot();
      f.points.assign(POINTS, {0.0, static_cast<float>(i), 0.0F});
      link.publish_frame();
    }
    done.store(true);
  });
  float last = 0.0F;
  bool complete = true;
  bool ordered = true;
  const auto check = [&] {
    const auto& p = link.frame().points;
    for (const auto& point : p) {
      complete = complete && point.magnitude == p.front().magnitude;
    }
    ordered = ordered && p.front().magnitude >= last;
    last = p.front().magnitude;
  };
  while (!done.load()) {
    if (link.update_frame()) {
      check();
    }
  }
  writer.join();
  link.update_frame();  // the last frame, if not seen yet
  if (!link.frame().points.empty()) {
    check();
  }
  EXPECT_TRUE(complete);
  EXPECT_TRUE(ordered);
  EXPECT_EQ(last, static_cast<float>(FRAMES));
}

/// True once @p condition holds, polling for at most 5 s.
template <typename F>
bool eventually(F condition) {
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < deadline) {
    if (condition()) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return false;
}

// Whole path with the real worker thread and the group's analyzer: the
// "GUI" (this thread) sends settings, the samples go through the queue,
// and a frame with those settings comes back, without touching the
// analyzer from this thread.
TEST(InstrumentLink, WorksWithTheInstrumentThread) {
  const double fs = 48000.0;
  auto queue =
      std::make_shared<acquisition::frame_queue>(static_cast<std::size_t>(fs));
  auto link = std::make_shared<spectrum_link>();
  app::instrument_worker worker(
      queue,
      app::instrument_set{instruments::make_oscilloscope(),
                          instruments::make_spectrum_analyzer(),
                          instruments::make_spectrogram()},
      app::instrument_worker::DEFAULT_CHUNK_FRAMES, nullptr, link);
  worker.start(fs);

  spectrum_settings s;
  s.width = 400;
  s.low_frequency = 500.0;
  s.high_frequency = 1500.0;
  s.quantity = spectrum_quantity::both;
  link->request_settings(s);

  // 0.3 s of 1 kHz on A and silence on B, pushed like the audio thread.
  std::vector<float> a(480);
  const std::vector<float> b(480, 0.0F);
  for (std::size_t block = 0; block < 30; ++block) {
    for (std::size_t i = 0; i < a.size(); ++i) {
      const double n = static_cast<double>(block * a.size() + i);
      a[i] = static_cast<float>(
          0.5 * std::cos(2.0 * std::numbers::pi * 1000.0 * n / fs));
    }
    ASSERT_TRUE(queue->push(a, b));
  }

  ASSERT_TRUE(eventually([&] {
    return link->update_frame() && link->frame().points.size() == 400U;
  }));
  const auto& frame = link->frame();
  EXPECT_DOUBLE_EQ(frame.points.front().frequency, 500.0);
  EXPECT_EQ(frame.output_points.size(), 400U);
  worker.stop();
}

}  // namespace
