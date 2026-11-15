/* Pruebas unitarias iniciales para los envoltorios RAII de FFTW (Issue 5).
 * 
 * Generado por: Agentic AI OpenCode
 * Guiado por: Mariano Mora
 * Razón guía: Creación y ampliación de pruebas unitarias con GoogleTest para validar la asignación, alineación y destrucción segura de recursos FFTW.
 */

#include <gtest/gtest.h>

#include <complex>
#include <vector>

#include "dsp/fftwf_allocator.h"
#include "dsp/fftwf_plan.h"

extern "C" {
#include <fftw3.h>
}

namespace {

TEST(FftwfAlignedBufferTest, AllocatesAndAccesses) {
  dsp::fftwf_aligned_buffer<float> buf(1024);
  EXPECT_FALSE(buf.empty());
  EXPECT_EQ(buf.size(), 1024u);
  EXPECT_NE(buf.data(), nullptr);
  for (std::size_t i = 0; i < buf.size(); ++i) {
    buf[i] = static_cast<float>(i);
  }
  EXPECT_FLOAT_EQ(buf[0], 0.0f);
  EXPECT_FLOAT_EQ(buf[1023], 1023.0f);
}

TEST(FftwfAlignedBufferTest, MoveSemantics) {
  dsp::fftwf_aligned_buffer<float> buf1(512);
  float* ptr = buf1.data();
  dsp::fftwf_aligned_buffer<float> buf2 = std::move(buf1);
  EXPECT_EQ(buf2.data(), ptr);
  EXPECT_EQ(buf1.data(), nullptr);
  EXPECT_EQ(buf1.size(), 0u);
}

TEST(FftwfAlignedBufferTest, EmptyBuffer) {
  dsp::fftwf_aligned_buffer<float> buf(0);
  EXPECT_TRUE(buf.empty());
  EXPECT_EQ(buf.data(), nullptr);
}

TEST(FftwfPlanTest, ForwardInversePlanCreation) {
  const int n = 64;
  dsp::fftwf_aligned_buffer<fftwf_complex> in(n);
  dsp::fftwf_aligned_buffer<fftwf_complex> out(n);
  dsp::fftwf_forward_plan fwd(n, in.data(), out.data(), FFTW_ESTIMATE);
  dsp::fftwf_inverse_plan inv(n, out.data(), in.data(), FFTW_ESTIMATE);
  EXPECT_TRUE(fwd.valid());
  EXPECT_TRUE(inv.valid());
  fwd.execute();
  inv.execute();
}

TEST(FftwfPlanTest, PlanMoveSemantics) {
  const int n = 32;
  dsp::fftwf_aligned_buffer<fftwf_complex> in(n);
  dsp::fftwf_aligned_buffer<fftwf_complex> out(n);
  dsp::fftwf_forward_plan fwd1(n, in.data(), out.data(), FFTW_ESTIMATE);
  EXPECT_TRUE(fwd1.valid());
  dsp::fftwf_forward_plan fwd2 = std::move(fwd1);
  EXPECT_TRUE(fwd2.valid());
  EXPECT_FALSE(fwd1.valid());
}

// Pruebas de los planes reales r2c y c2r.
// Generado por: Claude Opus 5.5 (Anthropic). Guiado por: José Barquero.

TEST(FftwfPlanTest, RealPlansRoundTripScaledByN) {
  const int n = 32;
  dsp::fftwf_aligned_buffer<float> time(n);
  dsp::fftwf_aligned_buffer<fftwf_complex> freq(n / 2 + 1);
  dsp::fftwf_r2c_plan fwd(n, time.data(), freq.data());
  dsp::fftwf_c2r_plan inv(n, freq.data(), time.data());
  ASSERT_TRUE(fwd.valid());
  ASSERT_TRUE(inv.valid());

  std::vector<float> original(n);
  for (int i = 0; i < n; ++i) {
    original[i] = static_cast<float>(i % 5) - 2.0F;
    time[i] = original[i];
  }
  fwd.execute();
  inv.execute();
  // FFTW's inverse is unnormalized: the result is n times the input.
  for (int i = 0; i < n; ++i) {
    EXPECT_NEAR(time[i] / static_cast<float>(n), original[i], 1e-5F);
  }
}

TEST(FftwfPlanTest, RealPlanMoveSemantics) {
  const int n = 16;
  dsp::fftwf_aligned_buffer<float> time(n);
  dsp::fftwf_aligned_buffer<fftwf_complex> freq(n / 2 + 1);
  dsp::fftwf_r2c_plan first(n, time.data(), freq.data());
  dsp::fftwf_r2c_plan second = std::move(first);
  EXPECT_TRUE(second.valid());
  EXPECT_FALSE(first.valid());
}

}  // namespace
