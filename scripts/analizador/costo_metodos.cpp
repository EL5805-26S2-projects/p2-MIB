/* Costo por cuadro de los métodos candidatos del analizador (M2-01).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-01, medir con FFTW el costo de cada método para varios P
 *             y anchos de vista antes de elegir uno.
 *
 * Modificación: usa dsp::real_fft y dsp::chirp_z del programa en lugar de
 * su propia FFT y su propia chirp-z, y el tamaño de la FFT con relleno lo
 * calcula dsp::real_fft_size.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 7 (una sola implementación del algoritmo, DRY)
 * y decisión 5 (una sola regla de tamaño, SSOT).
 */

// Costo por cuadro (un canal) de los métodos candidatos de M2-01, con las
// mismas clases que usa el estimador del programa (planes FFTW_ESTIMATE,
// #25 decisión 6).
//
//   fft : dsp::real_fft de tamaño nfft = dsp::real_fft_size(Z N) sobre N
//         muestras ventaneadas y rellenas con ceros, más la magnitud de
//         sus nfft/2+1 bins.
//   czt : un dsp::chirp_z por tramo de M puntos, más la magnitud de los M
//         puntos.  Los chirps, el núcleo y los planes se construyen una vez
//         (no entran en el costo por cuadro).
//   hibr: la FFT, si alguna celda la usa, más los tramos del híbrido.
//
// Los tramos de chirp-z (cuántos y de cuántos puntos) los decide el
// prototipo en Python, para poder comparar Z y agrupaciones que el programa
// no usa.  La frecuencia inicial y el paso de cada tramo no cambian el
// costo, así que se fijan en 100 Hz y 0,5 Hz.
//
// Entrada (stdin): líneas de tamanos_escenarios.py
//   nombre;fs;N;Z*N;M1,M2,...;hibrido_usa_fft;Mh1,Mh2,...
// Compilar (desde scripts/analizador):
//   g++ -O2 -std=c++20 -I../../include costo_metodos.cpp
//       ../../src/dsp/real_fft.cpp ../../src/dsp/chirp_z.cpp
//       ../../src/dsp/fft_size.cpp -lfftw3f -o costo_metodos
// Ejecutar: python3 tamanos_escenarios.py | ./costo_metodos
//
// No forma parte de la aplicación ni de meson.build: es un respaldo de las
// decisiones de M2-01 y #25.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "dsp/chirp_z.h"
#include "dsp/fft_size.h"
#include "dsp/real_fft.h"

namespace {

using cf = std::complex<float>;
using clk = std::chrono::steady_clock;

constexpr double SEGMENT_START_HZ = 100.0;
constexpr double SEGMENT_STEP_HZ = 0.5;

/// Mean time of @p f, in microseconds, after a short warm-up.
template <class F>
double time_us(F&& f) {
  for (int i = 0; i < 3; ++i) {
    f();
  }
  int reps = 0;
  const auto t0 = clk::now();
  double elapsed = 0;
  do {
    f();
    ++reps;
    elapsed = std::chrono::duration<double>(clk::now() - t0).count();
  } while (elapsed < 0.4 && reps < 2000);
  return 1e6 * elapsed / reps;
}

/// Sizes separated by commas; "-" means none.
std::vector<std::size_t> parse_sizes(const std::string& text) {
  std::vector<std::size_t> sizes;
  if (text == "-") {
    return sizes;
  }
  std::stringstream ss(text);
  for (std::string t; std::getline(ss, t, ',');) {
    sizes.push_back(std::stoul(t));
  }
  return sizes;
}

/// One chirp-z per segment of @p sizes points, with their output buffers.
struct segments {
  std::vector<dsp::chirp_z> transforms;
  std::vector<cf> values;
  std::vector<float> magnitudes;

  segments(std::size_t n, const std::vector<std::size_t>& sizes, double fs) {
    std::size_t total = 0;
    for (const std::size_t m : sizes) {
      transforms.emplace_back(n, m, SEGMENT_START_HZ / fs,
                              SEGMENT_STEP_HZ / fs);
      total += m;
    }
    values.resize(total);
    magnitudes.resize(total);
  }

  void run(std::span<const float> xw) {
    std::span<cf> out{values};
    for (dsp::chirp_z& c : transforms) {
      c.compute(xw, out.first(c.points()));
      out = out.subspan(c.points());
    }
    for (std::size_t k = 0; k < values.size(); ++k) {
      magnitudes[k] = std::abs(values[k]);
    }
  }

  [[nodiscard]] std::size_t points() const {
    return values.size();
  }
};

}  // namespace

int main() {
  std::string line;
  std::cout << "escenario                          N      nfft  tramos  "
               "M_total    fft[ms]  czt[ms]  hibr[ms]\n";
  while (std::getline(std::cin, line)) {
    std::stringstream ss(line);
    std::string name, fs_s, n_s, zn_s, ms_s, hf_s, hms_s;
    std::getline(ss, name, ';');
    std::getline(ss, fs_s, ';');
    std::getline(ss, n_s, ';');
    std::getline(ss, zn_s, ';');
    std::getline(ss, ms_s, ';');
    std::getline(ss, hf_s, ';');
    std::getline(ss, hms_s, ';');
    const double fs = std::stod(fs_s);
    const std::size_t n = std::stoul(n_s);
    const std::size_t nfft = dsp::real_fft_size(std::stoul(zn_s));

    std::vector<float> xw(n);
    for (std::size_t k = 0; k < n; ++k) {
      xw[k] = static_cast<float>(std::sin(0.01 * static_cast<double>(k)));
    }

    // --- FFT con relleno de ceros
    dsp::real_fft fft{nfft};
    std::vector<float> magf(fft.bins());
    const double t_fft = time_us([&] {
      auto signal = fft.signal();
      std::copy(xw.begin(), xw.end(), signal.begin());
      std::fill(signal.begin() + static_cast<std::ptrdiff_t>(n), signal.end(),
                0.0F);
      fft.forward();
      const auto bins = fft.spectrum();
      for (std::size_t k = 0; k < bins.size(); ++k) {
        magf[k] = std::abs(bins[k]);
      }
    });

    // --- chirp-z por tramos
    const auto czt_sizes = parse_sizes(ms_s);
    segments czt{n, czt_sizes, fs};
    const double t_czt = time_us([&] { czt.run(xw); });

    // --- híbrido: FFT (si alguna celda la usa) + chirp-z en celdas angostas
    segments hybrid{n, parse_sizes(hms_s), fs};
    double t_h = time_us([&] { hybrid.run(xw); });
    if (hf_s == "1") {
      t_h += t_fft;
    }

    std::printf("%-32s %7zu %8zu %6zu %8zu %9.3f %8.3f %9.3f\n", name.c_str(),
                n, nfft, czt_sizes.size(), czt.points(), t_fft / 1e3,
                t_czt / 1e3, t_h / 1e3);
  }
  return 0;
}
