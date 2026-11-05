/**
 * @file test_alsa_transfer.cpp
 * @brief Unit tests of the ALSA block transfer with xrun recovery.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <utility>
#include <vector>

#include "backends/alsa_transfer.h"

namespace {

using dsp::transfer_block;

constexpr std::size_t FRAMES = 256;

/// A PCM stand-in that answers each call with the next scripted result
/// (frames, or a negative errno), and records the offsets it was asked.
struct scripted_pcm {
  explicit scripted_pcm(std::vector<long> scripted)
      : answers(std::move(scripted)) {}

  std::vector<long> answers;
  std::size_t next{0};
  std::vector<std::size_t> offsets;
  int recoveries{0};
  int recover_result{0};

  long io(std::size_t offset, std::size_t count) {
    offsets.push_back(offset);
    const long a =
        next < answers.size() ? answers[next++] : static_cast<long>(count);
    return a > 0 ? std::min<long>(a, static_cast<long>(count)) : a;
  }
  int recover(int) {
    ++recoveries;
    return recover_result;
  }
  dsp::transfer_result run() {
    return transfer_block(
        FRAMES, [this](std::size_t o, std::size_t c) { return io(o, c); },
        [this](int e) { return recover(e); });
  }
};

TEST(AlsaTransferTest, TransfersAWholeBlockAtOnce) {
  scripted_pcm pcm{{256}};
  const auto r = pcm.run();
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(r.xruns, 0u);
  EXPECT_EQ(pcm.offsets, (std::vector<std::size_t>{0}));
}

TEST(AlsaTransferTest, CompletesShortTransfers) {
  scripted_pcm pcm{{100, 100, 100}};
  EXPECT_TRUE(pcm.run().ok);
  EXPECT_EQ(pcm.offsets, (std::vector<std::size_t>{0, 100, 200}));
}

TEST(AlsaTransferTest, RecoversFromAnXrunAndContinues) {
  scripted_pcm pcm{{100, -EPIPE, 156}};
  const auto r = pcm.run();
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(r.xruns, 1u);
  EXPECT_EQ(pcm.recoveries, 1);
  EXPECT_EQ(pcm.offsets, (std::vector<std::size_t>{0, 100, 100}));
}

TEST(AlsaTransferTest, RetriesInterruptionsWithoutRecovery) {
  scripted_pcm pcm{{-EINTR, -EAGAIN, 0, 256}};
  EXPECT_TRUE(pcm.run().ok);
  EXPECT_EQ(pcm.recoveries, 0);
}

TEST(AlsaTransferTest, FailsWhenTheDeviceIsGone) {
  scripted_pcm pcm{{-ENODEV}};
  const auto r = pcm.run();
  EXPECT_FALSE(r.ok);
  EXPECT_EQ(r.error, -ENODEV);
  EXPECT_EQ(pcm.recoveries, 0);
}

TEST(AlsaTransferTest, FailsWhenRecoveryFails) {
  scripted_pcm pcm{{-EPIPE}};
  pcm.recover_result = -EBADFD;
  const auto r = pcm.run();
  EXPECT_FALSE(r.ok);
  EXPECT_EQ(r.error, -EBADFD);
}

TEST(AlsaTransferTest, GivesUpOnAnEndlessXrun) {
  scripted_pcm pcm{std::vector<long>(20, -EPIPE)};
  const auto r = pcm.run();
  EXPECT_FALSE(r.ok);
  EXPECT_EQ(r.error, -EPIPE);
  EXPECT_EQ(pcm.recoveries, dsp::ALSA_MAX_RETRIES);
}

}  // namespace
