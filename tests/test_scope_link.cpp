/* Pruebas del enlace del osciloscopio: semántica de cada dirección y
 * funcionamiento con el hilo de los instrumentos real, como en la
 * aplicación.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar el camino GUI -> hilo de instrumentos ->
 * osciloscopio -> GUI sin mutex (M1-07).
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

#include "acquisition/frame_queue.h"
#include "app/instrument_worker.h"
#include "app/scope_link.h"
#include "instruments/factory.h"

namespace {

using instruments::scope_settings;
using instruments::scope_trigger_mode;

/// Polls @p condition every millisecond for up to two seconds.
template <typename Condition>
bool eventually(Condition condition) {
  for (int k = 0; k < 2000; ++k) {
    if (condition()) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return false;
}

}  // namespace

// Settings sent by the GUI arrive once, and only the newest.
TEST(ScopeLinkTest, SettingsArriveOnceAndNewestFirst) {
  app::scope_link link;
  scope_settings out;
  EXPECT_FALSE(link.take_settings(out));
  scope_settings s;
  s.seconds_per_division = 2e-3;
  link.request_settings(s);
  s.seconds_per_division = 5e-3;
  link.request_settings(s);
  ASSERT_TRUE(link.take_settings(out));
  EXPECT_DOUBLE_EQ(out.seconds_per_division, 5e-3);
  EXPECT_FALSE(link.take_settings(out));
}

// An order is consumed exactly once, however many times it was sent.
TEST(ScopeLinkTest, OrdersAreConsumedOnce) {
  app::scope_link link;
  EXPECT_FALSE(link.take_rearm());
  link.request_rearm();
  link.request_rearm();
  EXPECT_TRUE(link.take_rearm());
  EXPECT_FALSE(link.take_rearm());
  link.request_autoscale();
  EXPECT_TRUE(link.take_autoscale_request());
  EXPECT_FALSE(link.take_autoscale_request());
}

// A frame rendered into the slot reaches the GUI only when published.
TEST(ScopeLinkTest, FramesReachTheGuiWhenPublished) {
  app::scope_link link;
  link.frame_slot().triggered = true;
  EXPECT_FALSE(link.update_frame());  // not published yet
  link.publish_frame();
  ASSERT_TRUE(link.update_frame());
  EXPECT_TRUE(link.frame().triggered);
  EXPECT_FALSE(link.update_frame());
}

// Autoscale proposals go back to the GUI.
TEST(ScopeLinkTest, ProposalsReachTheGui) {
  app::scope_link link;
  scope_settings proposal;
  EXPECT_FALSE(link.take_autoscale(proposal));
  scope_settings p;
  p.fs_per_division = {0.5, 0.2};
  link.publish_autoscale(p);
  ASSERT_TRUE(link.take_autoscale(proposal));
  EXPECT_DOUBLE_EQ(proposal.fs_per_division[0], 0.5);
}

// Whole path with the real worker thread and the group's oscilloscope:
// the "GUI" (this thread) sends settings, the samples go through the
// queue, and frames and an autoscale proposal come back, all without
// touching the oscilloscope from this thread.
TEST(ScopeLinkTest, WorksWithTheInstrumentThread) {
  const double fs = 48000.0;
  auto queue =
      std::make_shared<acquisition::frame_queue>(static_cast<std::size_t>(fs));
  auto link = std::make_shared<app::scope_link>();
  app::instrument_worker worker(
      queue,
      app::instrument_set{instruments::make_oscilloscope(),
                          instruments::make_spectrum_analyzer(),
                          instruments::make_spectrogram()},
      app::instrument_worker::DEFAULT_CHUNK_FRAMES, link);
  worker.start(fs);

  scope_settings s;
  s.trigger_mode = scope_trigger_mode::normal;
  s.trigger.level = 0.1f;
  link->request_settings(s);

  // 0.3 s of a 500 Hz sine on A, pushed like the audio thread would.
  std::vector<float> a(480);
  const std::vector<float> b(480, 0.0f);
  for (std::size_t block = 0; block < 30; ++block) {
    for (std::size_t i = 0; i < a.size(); ++i) {
      const double n = static_cast<double>(block * a.size() + i);
      a[i] = static_cast<float>(
          0.4 * std::sin(2.0 * std::numbers::pi * 500.0 * n / fs));
    }
    ASSERT_TRUE(queue->push(a, b));
  }

  ASSERT_TRUE(eventually([&] { return link->update_frame(); }));
  EXPECT_TRUE(link->frame().triggered);
  EXPECT_FALSE(link->frame().traces[0].empty());

  link->request_autoscale();
  scope_settings proposal;
  ASSERT_TRUE(eventually([&] { return link->take_autoscale(proposal); }));
  EXPECT_NEAR(proposal.trigger.level, 0.0f, 0.01f);
  worker.stop();
}
