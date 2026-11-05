/**
 * @file test_infrastructure.cpp
 * @brief Exemplary unit tests for the infrastructure provided to students.
 * @version v0.6.0
 *
 * Copyright (C) 2023-2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 *
 * @par How to read these tests
 *
 * This file serves as a reference for how unit tests should be written in
 * this project.  Before writing your own tests, study this file and note:
 *
 *   1. Every TEST() has a single, explicit assertion purpose named in the
 *      test name: PassthroughWhenEmpty, WrapAroundCorrectly, etc.
 *   2. Normal cases AND boundary/extreme cases are both tested.
 *   3. Boundary cases are labelled with comments explaining WHY they are
 *      boundaries (e.g. "full buffer", "lag 0").
 *   4. No test shares state with another: each test constructs its own
 *      objects from scratch.  Tests are independent and can run in any
 *      order.
 *   5. EXPECT_* is used (not ASSERT_*) unless a later check would crash
 *      on a failed earlier one.  ASSERT_* aborts the current test; use it
 *      only when subsequent lines would dereference a null pointer or
 *      access out-of-bounds memory.
 *   6. Floating-point comparisons use EXPECT_NEAR with an explicit
 *      tolerance rather than EXPECT_FLOAT_EQ, so the tolerance is
 *      visible and reviewable.
 *   7. Each TEST group (TestSuiteName) covers exactly one class.
 */

#include <fftw3.h>
#include <gtest/gtest.h>

#include <cmath>
#include <cstring>
#include <numeric>
#include <span>
#include <vector>

#include "core/audio_pipeline.h"
#include "core/audio_processor.h"
#include "core/audio_types.h"
#include "core/prealloc_ringbuffer.h"
#include "dsp/volume.h"

using namespace dsp;
using namespace dsp::fixed_point;

// ===========================================================================
// Helpers shared by multiple test suites
// ===========================================================================

/// Tolerance for single-precision floating-point comparisons.
/// Q1.15 round-trip errors are bounded by 1 LSB ≈ 3.05e-5, so 1e-4 covers
/// float rounding as well.
static constexpr float FLOAT_TOL = 1e-4f;

// ===========================================================================
// prealloc_ringbuffer
// ===========================================================================

TEST(PreallocRingbufferTest, DefaultConstructorIsEmpty) {
  dsp::prealloc_ringbuffer<int> rb;
  EXPECT_EQ(rb.size(), 0u);
  EXPECT_EQ(rb.capacity(), 0u);
  EXPECT_TRUE(rb.empty());
  // A zero-capacity buffer is BOTH empty and full: there is no storage, so
  // a producer guarding with if (!full()) must refuse to write.  See the
  // note on prealloc_ringbuffer::full().
  EXPECT_TRUE(rb.full());
}

TEST(PreallocRingbufferTest, PushOnZeroCapacityIsSafeNoop) {
  // Boundary: push_back() must not attempt "% 0" on an unallocated buffer.
  dsp::prealloc_ringbuffer<int> rb;
  EXPECT_NO_FATAL_FAILURE(rb.push_back());
  EXPECT_EQ(rb.size(), 0u);
}

TEST(PreallocRingbufferTest, AllocateSetsCapacityAndEmpty) {
  dsp::prealloc_ringbuffer<int> rb;
  rb.allocate(8, 0);
  EXPECT_EQ(rb.capacity(), 8u);
  EXPECT_EQ(rb.size(), 0u);
  EXPECT_TRUE(rb.empty());
  EXPECT_FALSE(rb.full());
}

TEST(PreallocRingbufferTest, PushBackIncreasesSize) {
  dsp::prealloc_ringbuffer<int> rb(4, 0);
  rb.push_back();
  EXPECT_EQ(rb.size(), 1u);
  rb.push_back();
  EXPECT_EQ(rb.size(), 2u);
}

TEST(PreallocRingbufferTest, FrontAndBackAccessAfterSinglePush) {
  dsp::prealloc_ringbuffer<int> rb(4, 99);
  rb.push_back();
  rb.back() = 42;
  EXPECT_EQ(rb.front(), 42);
  EXPECT_EQ(rb.back(), 42);
}

TEST(PreallocRingbufferTest, PopFrontDecreasesSize) {
  dsp::prealloc_ringbuffer<int> rb(4, 0);
  rb.push_back();
  rb.push_back();
  rb.pop_front();
  EXPECT_EQ(rb.size(), 1u);
}

TEST(PreallocRingbufferTest, PopFrontOnEmptyIsNoop) {
  dsp::prealloc_ringbuffer<int> rb(4, 0);
  // Boundary: pop on empty buffer must not crash or corrupt state.
  rb.pop_front();
  EXPECT_EQ(rb.size(), 0u);
  EXPECT_TRUE(rb.empty());
}

TEST(PreallocRingbufferTest, FullBufferDetectedAtCapacity) {
  dsp::prealloc_ringbuffer<int> rb(3, 0);
  rb.push_back();
  rb.push_back();
  rb.push_back();
  // Boundary: exactly at capacity.
  EXPECT_TRUE(rb.full());
  EXPECT_EQ(rb.size(), 3u);
}

TEST(PreallocRingbufferTest, WrapAroundCorrectly) {
  // Push N elements into a buffer of capacity N, then pop all of them,
  // then push N more and verify the second batch is accessible.
  // This exercises the modulo wrap-around of start_ and end_.
  dsp::prealloc_ringbuffer<int> rb(4, -1);

  // First batch
  for (int i = 0; i < 4; ++i) {
    rb.push_back();
    rb.back() = i;
  }
  for (int i = 0; i < 4; ++i) {
    rb.pop_front();
  }
  EXPECT_TRUE(rb.empty());

  // Second batch — indices must have wrapped around inside the backing array.
  for (int i = 10; i < 14; ++i) {
    rb.push_back();
    rb.back() = i;
  }
  EXPECT_EQ(rb.size(), 4u);
  for (int i = 0; i < 4; ++i) {
    EXPECT_EQ(rb[i], 10 + i);
  }
}

TEST(PreallocRingbufferTest, OverwriteOldestWhenFull) {
  // When push_back() is called on a full buffer the oldest element must
  // be silently discarded (overwrite policy for streaming ring buffers).
  dsp::prealloc_ringbuffer<int> rb(3, 0);
  rb.push_back();
  rb.back() = 1;
  rb.push_back();
  rb.back() = 2;
  rb.push_back();
  rb.back() = 3;
  // Buffer full: [1, 2, 3].  Push a 4th element.
  rb.push_back();
  rb.back() = 4;
  // Oldest element (1) must have been discarded; front is now 2.
  // size() must REMAIN at capacity: the slot freed by discarding the head
  // is immediately reused by this push, so no net element is lost.
  EXPECT_EQ(rb.size(), 3u);
  EXPECT_EQ(rb.front(), 2);
  EXPECT_EQ(rb[1], 3);
  EXPECT_EQ(rb[2], 4);
}

TEST(PreallocRingbufferTest, RepeatedOverwriteHoldsCapacity) {
  // Regression: push_back() used to call pop_front() when full, which
  // decremented size_ even though the slot was immediately refilled.  The
  // buffer therefore shrank by one on every overwrite.  Pushing well past
  // capacity must leave size() pinned at capacity.
  dsp::prealloc_ringbuffer<int> rb(4, 0);
  for (int i = 0; i < 20; ++i) {
    rb.push_back();
    rb.back() = i;
  }
  EXPECT_EQ(rb.size(), 4u);
  EXPECT_TRUE(rb.full());
  // The four most recent values must be 16, 17, 18, 19.
  for (int i = 0; i < 4; ++i) {
    EXPECT_EQ(rb[i], 16 + i);
  }
}

TEST(PreallocRingbufferTest, RandomAccessMatchesFifoOrder) {
  dsp::prealloc_ringbuffer<int> rb(5, 0);
  for (int i = 0; i < 5; ++i) {
    rb.push_back();
    rb.back() = i * 10;
  }
  for (int i = 0; i < 5; ++i) {
    EXPECT_EQ(rb[i], i * 10);
  }
}

// ===========================================================================
// Q1.15 fixed-point arithmetic  (audio_types.h)
// ===========================================================================

TEST(FixedPointTest, ToQ15Boundaries) {
  // +1.0 is not representable; must saturate to Q15_MAX.
  EXPECT_EQ(to_q15(1.0f), Q15_MAX);
  // -1.0 is exactly representable as Q15_MIN.
  EXPECT_EQ(to_q15(-1.0f), Q15_MIN);
  // Zero must round to zero.
  EXPECT_EQ(to_q15(0.0f), 0);
}

TEST(FixedPointTest, ToQ15RoundTrip) {
  // A round-trip float → Q1.15 → float must be within 1 LSB of the
  // original value.  1 LSB in Q1.15 is 2^(-15) ≈ 3.05e-5.
  const std::vector<float> values = {0.5f, -0.5f, 0.25f, -0.75f, 0.1f};
  for (float v : values) {
    const float recovered = to_float(to_q15(v));
    EXPECT_NEAR(recovered, v, 2.0f / Q15_SCALE)
        << "Round-trip failed for input " << v;
  }
}

TEST(FixedPointTest, ToQ15OverRangeClamps) {
  // Values outside [-1, 1] must saturate, not overflow.
  EXPECT_EQ(to_q15(2.0f), Q15_MAX);
  EXPECT_EQ(to_q15(-2.0f), Q15_MIN);
  EXPECT_EQ(to_q15(1e6f), Q15_MAX);
}

TEST(FixedPointTest, AddQ15NormalCase) {
  EXPECT_EQ(add_q15(1000, 2000), 3000);
  EXPECT_EQ(add_q15(-1000, -500), -1500);
}

TEST(FixedPointTest, AddQ15SaturatesOnPositiveOverflow) {
  // Boundary: sum exceeds Q15_MAX.
  EXPECT_EQ(add_q15(20000, 20000), Q15_MAX);
}

TEST(FixedPointTest, AddQ15SaturatesOnNegativeOverflow) {
  // Boundary: sum goes below Q15_MIN.
  EXPECT_EQ(add_q15(-20000, -20000), Q15_MIN);
}

TEST(FixedPointTest, SubQ15NormalCase) {
  EXPECT_EQ(sub_q15(5000, 2000), 3000);
}

TEST(FixedPointTest, SubQ15Saturates) {
  // Q15_MIN - Q15_MAX would underflow a 16-bit integer without saturation.
  EXPECT_EQ(sub_q15(Q15_MIN, Q15_MAX), Q15_MIN);
}

TEST(FixedPointTest, MulQ15HalfTimesHalf) {
  // 0.5 × 0.5 = 0.25.  In Q1.15: 16384 × 16384 >> 15 ≈ 8192.
  // Allow ±1 for rounding.
  EXPECT_NEAR(mul_q15(16384, 16384), 8192, 1);
}

TEST(FixedPointTest, MulQ15SpecialOverflowCase) {
  // Boundary: Q15_MIN × Q15_MIN would produce 2^30 which overflows Q1.15.
  // Must saturate to Q15_MAX.
  EXPECT_EQ(mul_q15(Q15_MIN, Q15_MIN), Q15_MAX);
}

TEST(FixedPointTest, ToGainQ12RepresentsUnityExactly) {
  // 1.0 in Q4.12 is 4096 with no rounding error -- the reason the gain
  // coefficient uses this format rather than Q1.15.
  EXPECT_EQ(to_gain_q12(1.0f), 4096);
}

TEST(FixedPointTest, ToGainQ12HandlesGainsAboveUnity) {
  // Q4.12 reaches +8.0, so VOLUME_MAX_DB (+12 dB = x3.98) fits with room.
  EXPECT_NEAR(to_gain_q12(2.0f), 8192, 1);
  EXPECT_NEAR(to_gain_q12(3.98f), static_cast<int>(3.98f * 4096.0f), 2);
}

TEST(FixedPointTest, ToGainQ12SaturatesOutOfRange) {
  // Boundary: beyond the +/-8.0 range of Q4.12.
  EXPECT_EQ(to_gain_q12(100.0f), GAIN_MAX);
  EXPECT_EQ(to_gain_q12(-100.0f), GAIN_MIN);
}

TEST(FixedPointTest, ApplyGainUnityIsIdentity) {
  const gain_q12_t unity = to_gain_q12(1.0f);
  EXPECT_EQ(apply_gain_q15(16384, unity), 16384);
  EXPECT_EQ(apply_gain_q15(-16384, unity), -16384);
  EXPECT_EQ(apply_gain_q15(0, unity), 0);
}

TEST(FixedPointTest, ApplyGainAmplifies) {
  // 0.25 x 2.0 = 0.5  ->  8192 x 2 = 16384
  const gain_q12_t two = to_gain_q12(2.0f);
  EXPECT_NEAR(apply_gain_q15(8192, two), 16384, 2);
}

TEST(FixedPointTest, ApplyGainAttenuates) {
  // 0.5 x 0.5 = 0.25  ->  16384 x 0.5 = 8192
  const gain_q12_t half = to_gain_q12(0.5f);
  EXPECT_NEAR(apply_gain_q15(16384, half), 8192, 2);
}

TEST(FixedPointTest, ApplyGainSaturatesInsteadOfWrapping) {
  // The critical property: an over-range product must clamp, not wrap.
  // Wrapping would flip a loud positive sample to a loud negative one,
  // which is audible as harsh noise rather than clipping.
  const gain_q12_t four = to_gain_q12(4.0f);
  EXPECT_EQ(apply_gain_q15(Q15_MAX, four), Q15_MAX);
  EXPECT_EQ(apply_gain_q15(Q15_MIN, four), Q15_MIN);
}

TEST(FixedPointTest, MulQ15NegativeTimesPositive) {
  // (-0.5) × 0.5 = -0.25 → approximately -8192.
  EXPECT_NEAR(mul_q15(-16384, 16384), -8192, 1);
}

// ===========================================================================
// audio_pipeline
// ===========================================================================

/**
 * @brief A minimal concrete processor that adds a constant to every sample.
 *
 * Used to verify that the pipeline correctly chains stage outputs.
 * This is also a pedagogical example of how to write a minimal
 * concrete audio_processor subclass for testing.
 */
class adder_stage final : public audio_processor<float> {
 public:
  explicit adder_stage(float addend) : addend_(addend) {}
  void reset() override {}
  void process(std::span<const float> in, std::span<float> out) override {
    for (std::size_t i = 0; i < in.size(); ++i) {
      out[i] = in[i] + addend_;
    }
  }

 protected:
  void on_prepare([[maybe_unused]] std::size_t sr,
                  [[maybe_unused]] std::size_t bs) override {}

 private:
  float addend_;
};

TEST(AudioPipelineTest, EmptyPipelineIsPassthrough) {
  audio_pipeline<float> pipe;
  pipe.prepare(48000, 8);

  const std::vector<float> in = {1.0f, 2.0f, 3.0f, 4.0f};
  std::vector<float> out(4, 0.0f);
  pipe.process(in, out);

  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_FLOAT_EQ(out[i], in[i]);
  }
}

TEST(AudioPipelineTest, SingleStageIsApplied) {
  audio_pipeline<float> pipe;
  pipe.add_stage(std::make_shared<adder_stage>(10.0f));
  pipe.prepare(48000, 4);

  const std::vector<float> in = {1.0f, 2.0f, 3.0f, 4.0f};
  std::vector<float> out(4, 0.0f);
  pipe.process(in, out);

  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_FLOAT_EQ(out[i], in[i] + 10.0f);
  }
}

TEST(AudioPipelineTest, MultipleStagesChainedInOrder) {
  // Two stages: add 3, then add 7.  Result must be input + 10.
  audio_pipeline<float> pipe;
  pipe.add_stage(std::make_shared<adder_stage>(3.0f));
  pipe.add_stage(std::make_shared<adder_stage>(7.0f));
  pipe.prepare(48000, 4);

  const std::vector<float> in = {0.0f, 1.0f, 2.0f, 3.0f};
  std::vector<float> out(4, 0.0f);
  pipe.process(in, out);

  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_FLOAT_EQ(out[i], in[i] + 10.0f);
  }
}

TEST(AudioPipelineTest, PreparePropagatesToAllStages) {
  // Use a stage that stores the sample rate from on_prepare() and exposes it.
  class rate_recorder final : public audio_processor<float> {
   public:
    std::size_t recorded_rate{0};
    void reset() override {}
    void process(std::span<const float> in, std::span<float> out) override {
      std::memcpy(out.data(), in.data(), in.size_bytes());
    }

   protected:
    void on_prepare(std::size_t sr, [[maybe_unused]] std::size_t bs) override {
      recorded_rate = sr;
    }
  };

  auto rec = std::make_shared<rate_recorder>();
  audio_pipeline<float> pipe;
  pipe.add_stage(rec);
  pipe.prepare(44100, 256);

  EXPECT_EQ(rec->recorded_rate, 44100u);
}

TEST(AudioPipelineTest, ResetPropagatestoAllStages) {
  class reset_counter final : public audio_processor<float> {
   public:
    int resets{0};
    void reset() override {
      ++resets;
    }
    void process(std::span<const float> in, std::span<float> out) override {
      std::memcpy(out.data(), in.data(), in.size_bytes());
    }
  };

  auto rc = std::make_shared<reset_counter>();
  audio_pipeline<float> pipe;
  pipe.add_stage(rc);
  pipe.add_stage(rc);  // same stage twice to verify count
  pipe.prepare(48000, 64);
  pipe.reset();

  // reset() is called once for each entry in stages_.
  EXPECT_EQ(rc->resets, 2);
}

TEST(AudioPipelineTest, PrepareUpdatesGeometryAccessors) {
  // Verifies NVI contract that audio_processor records stream geometry.
  auto stage = std::make_shared<adder_stage>(1.0f);
  audio_pipeline<float> pipe;
  pipe.add_stage(stage);
  pipe.prepare(44100, 512);
  EXPECT_EQ(stage->sample_rate(), 44100u);
  EXPECT_EQ(stage->max_block_size(), 512u);
}

// ===========================================================================
// volume — the fully-implemented reference stage
// ===========================================================================

TEST(VolumeFloatTest, DefaultIsUnityGain) {
  volume<float> vol;
  vol.prepare(48000, 4);

  const std::vector<float> in = {0.5f, -0.5f, 0.25f, -0.25f};
  std::vector<float> out(4, 0.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_NEAR(out[i], in[i], FLOAT_TOL);
  }
}

TEST(VolumeFloatTest, ZeroDbIsUnityGain) {
  volume<float> vol;
  vol.prepare(48000, 4);
  vol.set_gain_db(0.0f);

  const std::vector<float> in = {0.5f, -0.5f};
  std::vector<float> out(2, 0.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_NEAR(out[i], in[i], FLOAT_TOL);
  }
}

TEST(VolumeFloatTest, SixDbDoublesAmplitude) {
  // +6.02 dB ≈ factor of 2.  We use exactly +6 dB which gives ~1.995×.
  volume<float> vol;
  vol.prepare(48000, 2);
  vol.set_gain_db(6.0f);

  const std::vector<float> in = {0.5f, -0.25f};
  std::vector<float> out(2, 0.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  const float factor = std::pow(10.0f, 6.0f / 20.0f);
  EXPECT_NEAR(out[0], in[0] * factor, FLOAT_TOL);
  EXPECT_NEAR(out[1], in[1] * factor, FLOAT_TOL);
}

TEST(VolumeFloatTest, MinusInfinityDbIsApproximatelySilent) {
  // VOLUME_MIN_DB = -60 dB → factor ≈ 0.001.  Output must be near zero.
  volume<float> vol;
  vol.prepare(48000, 2);
  vol.set_gain_db(VOLUME_MIN_DB);

  const std::vector<float> in = {1.0f, -1.0f};
  std::vector<float> out(2, 1.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  EXPECT_NEAR(out[0], 0.0f, 0.01f);
  EXPECT_NEAR(out[1], 0.0f, 0.01f);
}

TEST(VolumeFloatTest, GainAboveMaxIsClamped) {
  // Requesting more than VOLUME_MAX_DB must not crash and must produce
  // a gain no larger than 10^(VOLUME_MAX_DB/20).
  volume<float> vol;
  vol.prepare(48000, 1);
  vol.set_gain_db(100.0f);  // Way above VOLUME_MAX_DB = 12 dB

  const std::vector<float> in = {1.0f};
  std::vector<float> out(1, 0.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  const float max_gain = std::pow(10.0f, VOLUME_MAX_DB / 20.0f);
  EXPECT_LE(out[0], max_gain + FLOAT_TOL);
}

TEST(VolumeFloatTest, DisabledStageIsPassthrough) {
  volume<float> vol;
  vol.prepare(48000, 4);
  vol.set_gain_db(12.0f);  // Large gain that would change the signal.
  vol.set_enabled(false);

  const std::vector<float> in = {0.5f, -0.5f, 0.25f, -0.25f};
  std::vector<float> out(4, 0.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_FLOAT_EQ(out[i], in[i]);
  }
}

TEST(VolumeFloatTest, ReenablingRestoresGain) {
  volume<float> vol;
  vol.prepare(48000, 1);
  vol.set_gain_db(6.0f);
  vol.set_enabled(false);
  vol.set_enabled(true);

  const std::vector<float> in = {1.0f};
  std::vector<float> out(1, 0.0f);
  vol.process(std::span<const float>(in), std::span<float>(out));

  const float factor = std::pow(10.0f, 6.0f / 20.0f);
  EXPECT_NEAR(out[0], factor, FLOAT_TOL);
}

// --- Q1.15 volume ---

TEST(VolumeQ15Test, DefaultIsUnityGain) {
  volume<q15_t> vol;
  vol.prepare(48000, 4);

  const std::vector<q15_t> in = {16384, -16384, 8192, -8192};
  std::vector<q15_t> out(4, 0);
  vol.process(std::span<const q15_t>(in), std::span<q15_t>(out));

  // Unity is EXACT in Q4.12 (1.0 -> 4096), unlike the old Q1.15 gain
  // where unity was Q15_MAX = 0.99997 and lost an LSB on every sample.
  for (std::size_t i = 0; i < in.size(); ++i) {
    EXPECT_EQ(out[i], in[i]);
  }
}

TEST(VolumeQ15Test, DisabledIsPassthrough) {
  volume<q15_t> vol;
  vol.prepare(48000, 2);
  vol.set_gain_db(-20.0f);
  vol.set_enabled(false);

  const std::vector<q15_t> in = {10000, -10000};
  std::vector<q15_t> out(2, 0);
  vol.process(std::span<const q15_t>(in), std::span<q15_t>(out));

  EXPECT_EQ(out[0], in[0]);
  EXPECT_EQ(out[1], in[1]);
}

TEST(VolumeQ15Test, GainAboveZeroDbAmplifies) {
  // The Q4.12 gain format reaches +8.0, so +6 dB (x1.995) is representable
  // and must actually amplify -- exactly as the float specialisation does.
  volume<q15_t> vol;
  vol.prepare(48000, 1);
  vol.set_gain_db(6.0f);

  const std::vector<q15_t> in = {8192};  // 0.25 in float
  std::vector<q15_t> out(1, 0);
  vol.process(std::span<const q15_t>(in), std::span<q15_t>(out));

  // 0.25 x 1.995 = 0.4988 -> about 16345 in Q1.15.  Tolerance covers the
  // coarser 2^-12 resolution of the Q4.12 coefficient.
  const float factor = std::pow(10.0f, 6.0f / 20.0f);
  const int expected = static_cast<int>(8192.0f * factor);
  EXPECT_NEAR(out[0], expected, 16);
}

TEST(VolumeQ15Test, AmplificationSaturatesRatherThanWrapping) {
  // Driving a loud sample past full scale must CLAMP to Q15_MAX, never
  // wrap around to a negative value.  Wrapping would turn a loud passage
  // into loud noise; saturation merely clips it.
  //
  // This is the audible difference from the float specialisation, which
  // would carry 1.99 forward untouched and clip only at the converter.
  volume<q15_t> vol;
  vol.prepare(48000, 2);
  vol.set_gain_db(6.0f);  // x1.995

  const std::vector<q15_t> in = {Q15_MAX, Q15_MIN};
  std::vector<q15_t> out(2, 0);
  vol.process(std::span<const q15_t>(in), std::span<q15_t>(out));

  EXPECT_EQ(out[0], Q15_MAX);
  EXPECT_EQ(out[1], Q15_MIN);
}

// ===========================================================================
// FFTW (single precision)
// ===========================================================================

// DESIGN LORE: The statement requires FFTW for the frequency-domain stages,
// so the build links its single-precision library (fftw3f) into every
// target that compiles the DSP sources.  This test only proves that the
// library is linked: it must not show how to use FFTW.
TEST(FftwTest, SinglePrecisionLibraryIsLinked) {
  // fftwf_version is defined only by libfftw3f, so this fails to link
  // when the dependency is missing from the target.
  EXPECT_NE(std::strstr(fftwf_version, "fftw-3"), nullptr);
}
