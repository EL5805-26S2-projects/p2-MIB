/* Pruebas de la ruta del canal B: orden de las etapas, A como entrada de la
 * ruta, B como su salida y alineación entre ambos.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar FR-1 y FR-2 con la misma función que usa main.cpp.
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <vector>

#include "acquisition/frame_queue.h"
#include "app/processing_route.h"
#include "core/audio_pipeline.h"

namespace {

constexpr std::size_t SAMPLE_RATE = 48000;
constexpr std::size_t BLOCK = 64;
constexpr std::size_t BLOCKS = 16;

/// Pipeline with the route, prepared like the audio engine prepares it.
struct route_fixture {
  std::shared_ptr<acquisition::frame_queue> queue =
      std::make_shared<acquisition::frame_queue>();
  dsp::audio_pipeline<float> pipeline;
  app::processing_route route = app::build_processing_route(pipeline, queue);

  route_fixture() {
    pipeline.prepare(SAMPLE_RATE, BLOCK);
  }

  /// Runs BLOCKS blocks of a ramp through the pipeline and pops A and B.
  void run(std::vector<float>& a, std::vector<float>& b) {
    std::vector<float> in(BLOCK);
    std::vector<float> out(BLOCK);
    for (std::size_t k = 0; k < BLOCKS; ++k) {
      for (std::size_t i = 0; i < BLOCK; ++i) {
        in[i] = static_cast<float>((k * BLOCK + i) % 97) / 97.0f - 0.5f;
      }
      pipeline.process(in, out);
    }
    a.assign(BLOCK * BLOCKS, 0.0f);
    b.assign(BLOCK * BLOCKS, 0.0f);
    ASSERT_EQ(queue->pop(a, b), BLOCK * BLOCKS);
  }
};

}  // namespace

TEST(ProcessingRouteTest, BuildsTheSixStagesOfThePath) {
  route_fixture f;
  EXPECT_EQ(f.pipeline.size(), 6u);
  EXPECT_NE(f.route.tap_a, nullptr);
  EXPECT_NE(f.route.hum, nullptr);
  EXPECT_NE(f.route.equalizer, nullptr);
  EXPECT_NE(f.route.volume, nullptr);
  EXPECT_NE(f.route.delay, nullptr);
  EXPECT_NE(f.route.tap_b, nullptr);
}

TEST(ProcessingRouteTest, ChannelAIsTheSourceSignal) {
  route_fixture f;
  std::vector<float> a;
  std::vector<float> b;
  f.run(a, b);
  for (std::size_t n = 0; n < a.size(); ++n) {
    ASSERT_EQ(a[n], static_cast<float>(n % 97) / 97.0f - 0.5f) << "n=" << n;
  }
}

TEST(ProcessingRouteTest, WithEveryStageInactiveBIsA) {
  route_fixture f;  // P1 stages ship disabled and the volume at 0 dB
  std::vector<float> a;
  std::vector<float> b;
  f.run(a, b);
  EXPECT_EQ(a, b);
}

TEST(ProcessingRouteTest, BIsAlignedWithA) {
  // The rebound delay gives b[n] = a[n] + alpha * a[n - D]; any shift
  // between the channels would break this identity.
  route_fixture f;
  constexpr float kAlpha = 0.5f;
  constexpr std::size_t kDelay = SAMPLE_RATE / 1000;  // 1 ms
  f.route.delay->set_mode(dsp::delay_mode::rebound);
  f.route.delay->set_delay_ms(1.0f);
  f.route.delay->set_alpha(kAlpha);
  f.route.delay->set_enabled(true);

  std::vector<float> a;
  std::vector<float> b;
  f.run(a, b);
  for (std::size_t n = 0; n < a.size(); ++n) {
    const float delayed = n >= kDelay ? a[n - kDelay] : 0.0f;
    ASSERT_FLOAT_EQ(b[n], a[n] + kAlpha * delayed) << "n=" << n;
  }
}