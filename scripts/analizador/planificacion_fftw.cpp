/* Tiempo de planificar y de ejecutar las FFT de un cuadro del híbrido, con
 * FFTW_ESTIMATE o FFTW_MEASURE.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 6: elegir cómo planifica FFTW el estimador a
 * partir de lo que tarda configure() y lo que tarda cada cuadro.
 */

// Usa los envoltorios RAII del proyecto (fftwf_plan.h, fftwf_allocator.h),
// los mismos que usará el estimador, no FFTW directo.
//
// Un cuadro del híbrido hace una FFT real de nfft puntos y, por cada tramo
// de chirp-z, una FFT compleja directa y una inversa de L puntos.  Se mide
// el tiempo de crear todos esos planes (lo que costaría configure()) y el
// tiempo de ejecutarlos una vez (lo que costaría render()).
//
// Cada medición debe correr en un proceso nuevo: FFTW recuerda lo que ya
// planificó (wisdom) y un segundo plan del mismo tamaño saldría gratis.
//
// Uso: planificacion_fftw <estimate|measure> <nfft> [L1 L2 ...]
// Salida: "<plan_ms> <cuadro_ms>"
// Compilar: g++ -O2 -std=c++20 -I../../include planificacion_fftw.cpp
//           -lfftw3f -o planificacion_fftw

#include <fftw3.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dsp/fftwf_allocator.h"
#include "dsp/fftwf_plan.h"

namespace {

using clk = std::chrono::steady_clock;

double ms_since(clk::time_point t0) {
  return std::chrono::duration<double, std::milli>(clk::now() - t0).count();
}

struct complex_pair {
  dsp::fftwf_aligned_buffer<fftwf_complex> data;
  dsp::fftwf_forward_plan forward;
  dsp::fftwf_inverse_plan inverse;
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "uso: %s <estimate|measure> <nfft> [L ...]\n",
                 argv[0]);
    return 2;
  }
  const bool measure = std::strcmp(argv[1], "measure") == 0;
  const unsigned flags = measure ? FFTW_MEASURE : FFTW_ESTIMATE;
  const int nfft = std::atoi(argv[2]);

  dsp::fftwf_aligned_buffer<float> real_in(static_cast<std::size_t>(nfft));
  dsp::fftwf_aligned_buffer<fftwf_complex> real_out(
      static_cast<std::size_t>(nfft / 2 + 1));
  std::vector<complex_pair> pairs;
  pairs.reserve(static_cast<std::size_t>(argc - 3));
  for (int i = 3; i < argc; ++i) {
    pairs.push_back({dsp::fftwf_aligned_buffer<fftwf_complex>(
                         static_cast<std::size_t>(std::atoi(argv[i]))),
                     {},
                     {}});
  }

  // --- planificación (lo que costaría configure())
  const auto t_plan = clk::now();
  const dsp::fftwf_r2c_plan r2c(nfft, real_in.data(), real_out.data(), flags);
  for (auto& p : pairs) {
    const int n = static_cast<int>(p.data.size());
    p.forward = dsp::fftwf_forward_plan(n, p.data.data(), p.data.data(), flags);
    p.inverse = dsp::fftwf_inverse_plan(n, p.data.data(), p.data.data(), flags);
  }
  const double plan_ms = ms_since(t_plan);

  // Datos después de planificar: MEASURE sobrescribe los arreglos.
  for (int i = 0; i < nfft; ++i) {
    real_in[static_cast<std::size_t>(i)] = static_cast<float>(i % 97) * 1e-3f;
  }
  for (auto& p : pairs) {
    for (std::size_t i = 0; i < p.data.size(); ++i) {
      p.data[i][0] = static_cast<float>(i % 89) * 1e-3f;
      p.data[i][1] = 0.0f;
    }
  }

  // --- ejecución (lo que costaría cada cuadro)
  const auto frame = [&] {
    r2c.execute();
    for (const auto& p : pairs) {
      p.forward.execute();
      p.inverse.execute();
    }
  };
  for (int i = 0; i < 3; ++i) frame();  // calentamiento
  int reps = 0;
  const auto t_exec = clk::now();
  do {
    frame();
    ++reps;
  } while (ms_since(t_exec) < 400.0 && reps < 2000);
  const double frame_ms = ms_since(t_exec) / reps;

  std::printf("%.3f %.4f\n", plan_ms, frame_ms);
  return 0;
}
