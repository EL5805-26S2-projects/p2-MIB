/**
 * @file test_jack_backend.cpp
 * @brief Unit tests of the JACK backend that need a running JACK
 *        server (skipped without one).
 * @version v0.2.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstdlib>
#include <span>
#include <thread>

#include "backends/jack_backend.h"

namespace {

using namespace std::chrono_literals;

/// Periods a callback of the overrun test takes.
constexpr int OVERRUN_PERIODS = 3;

/// One step of busy work.  Called through a volatile pointer, so the
/// compiler cannot prove that it does not throw.
void work_step() {}
void (*volatile work)() = &work_step;

/// Busy-waits @p d, as a filter that cannot keep up would.  It is
/// noexcept and calls code the compiler cannot see, like a filter whose
/// noexcept process() calls FFTW: only then does a forced unwind through
/// it reach std::terminate.
void spin(std::chrono::duration<double> d) noexcept {
  const auto end = std::chrono::steady_clock::now() + d;
  while (std::chrono::steady_clock::now() < end) {
    work();
  }
}

TEST(JackBackendTest, StopsCleanlyAndCountsXrunsWhenTheCallbackOverruns) {
  // Regression: stop() closed the client while a slow callback ran;
  // JACK then cancelled the audio thread asynchronously, and the forced
  // unwind through a noexcept frame (here, the callback) called
  // std::terminate, aborting the program instead of letting it report.
  ::setenv("JACK_NO_START_SERVER", "1", 1);
  dsp::jack_backend backend;
  double period = 0.0;
  const bool ok = backend.initialize(
      "pds_test_overrun",
      [&period](std::span<const float>, std::span<float> out) noexcept {
        for (float& v : out) {
          v = 0.0f;
        }
        spin(std::chrono::duration<double>(OVERRUN_PERIODS * period));
      });
  if (!ok) {
    GTEST_SKIP() << "no JACK server running";
  }
  period = static_cast<double>(backend.buffer_size()) /
           static_cast<double>(backend.sample_rate());
  ASSERT_TRUE(backend.start());
  std::this_thread::sleep_for(300ms);
  backend.stop();  // aborted the test binary before the fix
  // A callback three periods long makes the server lose blocks.
  EXPECT_TRUE(backend.counts_xruns());
  EXPECT_GT(backend.xruns(), 0u);
}

}  // namespace
