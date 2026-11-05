/**
 * @file test_audio_backend.cpp
 * @brief Unit tests of what every audio backend inherits: the liveness
 *        flag and the xrun counter.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <span>
#include <string_view>

#include "backends/audio_backend.h"

namespace {

/// Minimal backend that exposes the protected hooks to the tests.
class fake_backend : public dsp::audio_backend {
 public:
  bool initialize(std::string_view, float_callback) override {
    return true;
  }
  bool initialize(std::string_view, q15_callback) override {
    return true;
  }
  bool start() override {
    return true;
  }
  void stop() override {}
  [[nodiscard]] std::size_t sample_rate() const noexcept override {
    return 48000;
  }
  [[nodiscard]] std::size_t buffer_size() const noexcept override {
    return 256;
  }
  void lose_blocks(std::size_t n) noexcept {
    add_xruns(n);
  }
};

TEST(AudioBackendTest, DoesNotCountXrunsUnlessItSaysSo) {
  const fake_backend b;
  EXPECT_FALSE(b.counts_xruns());
  EXPECT_EQ(b.xruns(), 0u);
}

TEST(AudioBackendTest, AccumulatesXruns) {
  fake_backend b;
  b.lose_blocks(2);
  b.lose_blocks(3);
  EXPECT_EQ(b.xruns(), 5u);
}

}  // namespace
