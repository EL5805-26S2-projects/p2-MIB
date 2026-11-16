/* Pruebas de las etapas de captura de los canales A y B en un pipeline.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar que A sea la entrada de la ruta y B su salida, del
 * mismo bloque y sin pérdidas (FR-1, FR-2, NFR-2).
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

#include "acquisition/capture_taps.h"
#include "acquisition/frame_queue.h"
#include "core/audio_pipeline.h"
#include "dsp/volume.h"

namespace {

constexpr std::size_t SAMPLE_RATE = 48000;
constexpr std::size_t BLOCK = 64;

/// Pipeline tap A → volume → tap B, as the route of channel B but short.
struct captured_pipeline {
  std::shared_ptr<acquisition::frame_queue> queue =
      std::make_shared<acquisition::frame_queue>();
  std::shared_ptr<acquisition::input_tap> tap_a =
      std::make_shared<acquisition::input_tap>();
  std::shared_ptr<dsp::volume<float>> volume =
      std::make_shared<dsp::volume<float>>();
  dsp::audio_pipeline<float> pipeline;

  captured_pipeline() {
    pipeline.add_stage(tap_a);
    pipeline.add_stage(volume);
    pipeline.add_stage(std::make_shared<acquisition::output_tap>(tap_a, queue));
    pipeline.prepare(SAMPLE_RATE, BLOCK);
  }
};

}  // namespace

TEST(CaptureTapsTest, OutputTapRejectsMissingParts) {
  auto queue = std::make_shared<acquisition::frame_queue>();
  auto tap_a = std::make_shared<acquisition::input_tap>();
  EXPECT_THROW(acquisition::output_tap(nullptr, queue), std::invalid_argument);
  EXPECT_THROW(acquisition::output_tap(tap_a, nullptr), std::invalid_argument);
  EXPECT_THROW(acquisition::output_tap(tap_a, queue, 0.0),
               std::invalid_argument);
}

TEST(CaptureTapsTest, PrepareSizesTheQueueFromTheSampleRate) {
  captured_pipeline p;
  const auto expected = static_cast<std::size_t>(
      std::ceil(acquisition::CAPTURE_QUEUE_SECONDS * SAMPLE_RATE));
  EXPECT_EQ(p.queue->capacity(), expected);
}

TEST(CaptureTapsTest, QueuesChannelAAndChannelBOfTheSameBlock) {
  captured_pipeline p;
  p.volume->set_gain_db(-6.0f);
  const float gain = std::pow(10.0f, -6.0f / 20.0f);

  std::vector<float> in(BLOCK);
  std::vector<float> out(BLOCK);
  constexpr std::size_t kBlocks = 20;
  for (std::size_t k = 0; k < kBlocks; ++k) {
    for (std::size_t i = 0; i < BLOCK; ++i) {
      in[i] = std::sin(0.01f * static_cast<float>(k * BLOCK + i));
    }
    p.pipeline.process(in, out);
  }

  std::vector<float> a(kBlocks * BLOCK);
  std::vector<float> b(kBlocks * BLOCK);
  ASSERT_EQ(p.queue->pop(a, b), kBlocks * BLOCK);
  for (std::size_t n = 0; n < a.size(); ++n) {
    const float x = std::sin(0.01f * static_cast<float>(n));
    ASSERT_FLOAT_EQ(a[n], x) << "n=" << n;
    ASSERT_NEAR(b[n], gain * x, 1e-6f) << "n=" << n;
  }
  EXPECT_EQ(p.queue->dropped_frames(), 0u);
}

TEST(CaptureTapsTest, TheTapsDoNotChangeTheSignal) {
  captured_pipeline p;  // volume at 0 dB: the path is the identity
  std::vector<float> in(BLOCK);
  std::vector<float> out(BLOCK);
  for (std::size_t i = 0; i < BLOCK; ++i) {
    in[i] = static_cast<float>(i) / BLOCK - 0.5f;
  }
  p.pipeline.process(in, out);
  EXPECT_EQ(out, in);
}

TEST(CaptureTapsTest, AFullQueueDropsWholeBlocksAndKeepsAlignment) {
  captured_pipeline p;
  const std::size_t capacity_blocks = p.queue->capacity() / BLOCK;
  std::vector<float> in(BLOCK);
  std::vector<float> out(BLOCK);
  for (std::size_t k = 0; k < capacity_blocks + 3; ++k) {
    for (std::size_t i = 0; i < BLOCK; ++i) {
      in[i] = static_cast<float>(k * BLOCK + i);
    }
    p.pipeline.process(in, out);
  }
  EXPECT_GT(p.queue->dropped_frames(), 0u);
  EXPECT_EQ(p.queue->dropped_frames() % BLOCK, 0u);

  std::vector<float> a(BLOCK);
  std::vector<float> b(BLOCK);
  while (p.queue->pop(a, b) > 0) {
    ASSERT_EQ(a, b);  // 0 dB: B equals A sample for sample
  }
}