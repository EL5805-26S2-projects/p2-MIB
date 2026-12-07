/* Pruebas de la plantilla de etapa con crossfade de la ruta B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Verificar con una etapa de ganancia sencilla la mezcla entre
 * configuraciones, la rampa de habilitación, los cambios durante una mezcla
 * y el reinicio, que antes repetía cada adaptador suavizado.
 */

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>

#include "dsp/crossfaded_stage.h"

namespace {

/// Stage whose output is its gain times the input.
struct gain_stage {
  float gain = 1.0F;
  bool enabled = false;
  void prepare(std::size_t, std::size_t) {}
  void reset() {}
  void set_enabled(bool value) {
    enabled = value;
  }
  void process(std::span<const float> in, std::span<float> out) {
    for (std::size_t i = 0; i < in.size(); ++i) {
      out[i] = gain * in[i];
    }
  }
};

constexpr std::size_t RATE = 1000;        // 1 sample = 1 ms
constexpr double CHANGE_SECONDS = 0.010;  // 10 samples
constexpr double BYPASS_SECONDS = 0.020;  // 20 samples
constexpr float TOLERANCE = 1e-5F;

/// Owner of the pair, as the smoothed adapters are.
class CrossfadedStageTest : public ::testing::Test {
 protected:
  /// Writes the current gain into one copy (defined first: it returns auto).
  auto configure() {
    return [this](gain_stage& copy) { copy.gain = gain; };
  }

  void prepare(bool enabled, float initial_gain) {
    gain = initial_gain;
    stage.set_enabled(enabled);
    stage.prepare(RATE, 64, configure());
  }

  /// Requests a new gain as the GUI does: parameter first, then the change.
  void change_gain(float value) {
    gain = value;
    stage.request_change();
  }

  template <std::size_t N>
  std::array<float, N> run_ones() {
    std::array<float, N> input{};
    input.fill(1.0F);
    std::array<float, N> output{};
    stage.process(input, output, configure());
    return output;
  }

  float gain = 1.0F;
  dsp::crossfaded_stage<gain_stage> stage{CHANGE_SECONDS, BYPASS_SECONDS};
};

}  // namespace

// Enabled and without changes, the output is the configured stage.
TEST_F(CrossfadedStageTest, EnabledStageOutputsTheConfiguredStage) {
  prepare(true, 2.0F);
  for (float sample : run_ones<16>()) {
    EXPECT_NEAR(sample, 2.0F, TOLERANCE);
  }
}

// Disabled, the output is the input (bypass).
TEST_F(CrossfadedStageTest, DisabledStagePassesTheInput) {
  prepare(false, 2.0F);
  for (float sample : run_ones<16>()) {
    EXPECT_NEAR(sample, 1.0F, TOLERANCE);
  }
}

// A change goes from the old to the new gain in a 10-sample linear ramp.
TEST_F(CrossfadedStageTest, ChangeCrossfadesOverTheChangeTime) {
  prepare(true, 1.0F);
  change_gain(3.0F);
  const auto out = run_ones<16>();
  for (std::size_t n = 0; n < 10; ++n) {
    const float beta = static_cast<float>(n + 1) / 10.0F;
    EXPECT_NEAR(out[n], 1.0F + beta * 2.0F, TOLERANCE) << "n = " << n;
  }
  for (std::size_t n = 10; n < out.size(); ++n) {
    EXPECT_NEAR(out[n], 3.0F, TOLERANCE) << "n = " << n;
  }
}

// A change during a crossfade waits for it and then starts its own.
TEST_F(CrossfadedStageTest, ChangeDuringACrossfadeIsAppliedAfterIt) {
  prepare(true, 1.0F);
  change_gain(3.0F);
  static_cast<void>(run_ones<4>());  // beta = 0.1 .. 0.4
  change_gain(5.0F);
  const auto second = run_ones<4>();  // still towards 3
  EXPECT_NEAR(second[3], 1.0F + 0.8F * 2.0F, TOLERANCE);
  const auto third = run_ones<4>();  // ends at 3 after 10 samples
  EXPECT_NEAR(third[1], 3.0F, TOLERANCE);
  EXPECT_NEAR(third[3], 3.0F, TOLERANCE);
  const auto fourth = run_ones<4>();  // new crossfade from 3 to 5
  EXPECT_NEAR(fourth[0], 3.0F + 0.1F * 2.0F, TOLERANCE);
}

// Disabling ramps the wet fraction from 1 to 0 in 20 samples.
TEST_F(CrossfadedStageTest, DisableRampsToTheDrySignal) {
  prepare(true, 2.0F);
  stage.set_enabled(false);
  EXPECT_FALSE(stage.is_enabled());
  const auto out = run_ones<20>();
  for (std::size_t n = 0; n < out.size(); ++n) {
    const float wet = 1.0F - static_cast<float>(n + 1) / 20.0F;
    EXPECT_NEAR(out[n], 1.0F + wet * 1.0F, TOLERANCE) << "n = " << n;
  }
  for (float sample : run_ones<8>()) {
    EXPECT_NEAR(sample, 1.0F, TOLERANCE);
  }
}

// Enabling ramps back from the dry to the processed signal.
TEST_F(CrossfadedStageTest, EnableRampsToTheProcessedSignal) {
  prepare(false, 2.0F);
  stage.set_enabled(true);
  const auto out = run_ones<20>();
  EXPECT_NEAR(out[0], 1.0F + 0.05F, TOLERANCE);
  EXPECT_NEAR(out[19], 2.0F, TOLERANCE);
}

// reset() applies the current parameters at once, without a ramp.
TEST_F(CrossfadedStageTest, ResetAppliesTheConfigurationWithoutRamp) {
  prepare(true, 1.0F);
  change_gain(3.0F);
  static_cast<void>(run_ones<4>());  // crossfade in progress
  stage.reset(configure());
  for (float sample : run_ones<8>()) {
    EXPECT_NEAR(sample, 3.0F, TOLERANCE);
  }
}

// prepare() rejects a stream without samples or without block size.
TEST_F(CrossfadedStageTest, PrepareRejectsAnEmptyGeometry) {
  EXPECT_THROW(stage.prepare(0, 64, configure()), std::invalid_argument);
  EXPECT_THROW(stage.prepare(RATE, 0, configure()), std::invalid_argument);
}
