/* Gestión de planes FFTW3 unidimensionales directos e inversos (Issue 3).
 *
 * Generado por: Agentic AI OpenCode
 * Guiado por: Mariano Mora
 * Razón guía: Implementación de envoltorios RAII para la creación y
 * destrucción segura de planes fftwf_plan_dft_1d (directos e inversos).
 *
 * Modificación: planes reales r2c y c2r, y validación del plan creado.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Transformadas reales para OLA, OLS y la convolución
 * particionada.
 *
 * Modificación: traslado al Proyecto 2 y formato con clang-format.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Reutilizar los envoltorios RAII de FFTW de la Tarea 3 en los
 * instrumentos; se descartan fftwf_plan.cpp (copia del header),
 * fftwf_allocator.cpp (vacío) y fftw_threading_guard (sin efecto). 
 */

#ifndef FFTWF_PLAN_H
#define FFTWF_PLAN_H

#include <stdexcept>
#include <utility>

extern "C" {
#include <fftw3.h>
}

namespace dsp {

/**
 * @brief RAII owner of one FFTW single-precision plan.
 *
 * Creates the plan on construction and destroys it on destruction.  It
 * cannot be copied (a copied plan would be destroyed twice), only moved.
 * Creating and destroying plans is not real-time safe and FFTW's planner
 * is not thread safe: objects of this class must be built and destroyed
 * outside the audio thread.  Only execute() may run on the audio thread.
 */
class fftwf_plan_wrapper {
 public:
  fftwf_plan_wrapper() noexcept = default;

  /// Complex 1D DFT of @p n points, in the direction given by @p sign.
  fftwf_plan_wrapper(int n, fftwf_complex* in, fftwf_complex* out, int sign,
                     unsigned int flags)
      : fftwf_plan_wrapper(fftwf_plan_dft_1d(n, in, out, sign, flags)) {}

  ~fftwf_plan_wrapper() {
    if (plan_ != nullptr) {
      fftwf_destroy_plan(plan_);
    }
  }

  fftwf_plan_wrapper(const fftwf_plan_wrapper&) = delete;
  fftwf_plan_wrapper& operator=(const fftwf_plan_wrapper&) = delete;

  fftwf_plan_wrapper(fftwf_plan_wrapper&& other) noexcept
      : plan_(std::exchange(other.plan_, nullptr)) {}

  fftwf_plan_wrapper& operator=(fftwf_plan_wrapper&& other) noexcept {
    if (this != &other) {
      if (plan_ != nullptr) {
        fftwf_destroy_plan(plan_);
      }
      plan_ = std::exchange(other.plan_, nullptr);
    }
    return *this;
  }

  /// Runs the transform on the arrays given at construction.  RT safe.
  void execute() const noexcept {
    if (plan_ != nullptr) {
      fftwf_execute(plan_);
    }
  }

  [[nodiscard]] fftwf_plan get() const noexcept {
    return plan_;
  }
  [[nodiscard]] bool valid() const noexcept {
    return plan_ != nullptr;
  }

  void swap(fftwf_plan_wrapper& other) noexcept {
    std::swap(plan_, other.plan_);
  }

 protected:
  /**
   * @brief Takes ownership of a plan just returned by FFTW.
   * @throws std::runtime_error if FFTW could not create it (null plan).
   */
  explicit fftwf_plan_wrapper(fftwf_plan plan) : plan_(plan) {
    if (plan_ == nullptr) {
      throw std::runtime_error("FFTW could not create the plan");
    }
  }

 private:
  fftwf_plan plan_ = nullptr;
};

/// Forward complex DFT of n points.
class fftwf_forward_plan final : public fftwf_plan_wrapper {
 public:
  fftwf_forward_plan() noexcept = default;
  fftwf_forward_plan(int n, fftwf_complex* in, fftwf_complex* out,
                     unsigned int flags = FFTW_ESTIMATE)
      : fftwf_plan_wrapper(n, in, out, FFTW_FORWARD, flags) {}
};

/// Inverse (unnormalized) complex DFT of n points.
class fftwf_inverse_plan final : public fftwf_plan_wrapper {
 public:
  fftwf_inverse_plan() noexcept = default;
  fftwf_inverse_plan(int n, fftwf_complex* in, fftwf_complex* out,
                     unsigned int flags = FFTW_ESTIMATE)
      : fftwf_plan_wrapper(n, in, out, FFTW_BACKWARD, flags) {}
};

/**
 * @brief Forward DFT of @p n real samples into n/2 + 1 complex bins.
 *
 * A real signal has a Hermitian spectrum, X[n - k] = conj(X[k]), so the
 * bins above n/2 carry no new information and FFTW does not compute them.
 */
class fftwf_r2c_plan final : public fftwf_plan_wrapper {
 public:
  fftwf_r2c_plan() noexcept = default;
  fftwf_r2c_plan(int n, float* in, fftwf_complex* out,
                 unsigned int flags = FFTW_ESTIMATE)
      : fftwf_plan_wrapper(fftwf_plan_dft_r2c_1d(n, in, out, flags)) {}
};

/**
 * @brief Inverse DFT of n/2 + 1 Hermitian bins into @p n real samples.
 *
 * Like every FFTW inverse, it is unnormalized: the result is n times the
 * true inverse DFT.  It also overwrites its input array (FFTW's default
 * for complex-to-real transforms), so the input must be scratch data.
 */
class fftwf_c2r_plan final : public fftwf_plan_wrapper {
 public:
  fftwf_c2r_plan() noexcept = default;
  fftwf_c2r_plan(int n, fftwf_complex* in, float* out,
                 unsigned int flags = FFTW_ESTIMATE)
      : fftwf_plan_wrapper(fftwf_plan_dft_c2r_1d(n, in, out, flags)) {}
};

}  // namespace dsp

#endif  // FFTWF_PLAN_H