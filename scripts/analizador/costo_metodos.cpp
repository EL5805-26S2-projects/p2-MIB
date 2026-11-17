/* Costo por cuadro de los métodos candidatos del analizador (M2-01).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: M2-01, medir con FFTW el costo de cada método para varios P
 *             y anchos de vista antes de elegir uno.
 */

// Costo por cuadro (un canal) de los dos métodos candidatos de M2-01,
// con FFTW en precisión simple, como lo usaría el analizador.
//
//   fft : FFT real de tamaño nfft (relleno de ceros) sobre N muestras
//         ventaneadas, más la magnitud de nfft/2+1 bins.
//   czt : por cada tramo de M puntos, Bluestein con FFT complejas de
//         tamaño L >= N+M-1: x*chirp -> FFT -> * H -> IFFT -> * chirp.
//         Los planes, los chirps y la FFT del núcleo H se calculan una vez
//         al configurar (no entran en el costo por cuadro).
//
// Entrada (stdin): líneas de tamanos_escenarios.py
// Compilar: g++ -O2 -std=c++20 costo_metodos.cpp -lfftw3f -o costo_metodos
// Ejecutar: python3 tamanos_escenarios.py | ./costo_metodos
//
// No forma parte de la aplicación ni de meson.build: es un respaldo de la
// decisión.  La implementación real irá en M2-04 con los envoltorios RAII.

#include <fftw3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <iostream>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using cf = std::complex<float>;
using clk = std::chrono::steady_clock;

namespace {

std::size_t fast_len(std::size_t n) {  // 2^a 3^b 5^c 7^d >= n
  for (std::size_t m = n;; ++m) {
    std::size_t r = m;
    for (std::size_t p : {2u, 3u, 5u, 7u}) {
      while (r % p == 0) r /= p;
    }
    if (r == 1)
      return m;
  }
}

struct czt_segment {
  std::size_t n, m, L;
  fftwf_complex *a, *h;  // trabajo y núcleo transformado
  std::vector<cf> chirp_in, chirp_out;
  fftwf_plan fwd, inv;

  czt_segment(std::size_t n_, std::size_t m_, double f0, double step, double fs)
      : n(n_), m(m_), L(fast_len(n_ + m_ - 1)) {
    a = fftwf_alloc_complex(L);
    h = fftwf_alloc_complex(L);
    fwd = fftwf_plan_dft_1d(int(L), a, a, FFTW_FORWARD, FFTW_MEASURE);
    inv = fftwf_plan_dft_1d(int(L), a, a, FFTW_BACKWARD, FFTW_MEASURE);
    const double pi = std::numbers::pi;
    chirp_in.resize(n);
    chirp_out.resize(m);
    for (std::size_t k = 0; k < n; ++k) {
      double ph = -2 * pi * (f0 * k / fs) - pi * step / fs * double(k * k);
      chirp_in[k] = cf(float(std::cos(ph)), float(std::sin(ph)));
    }
    for (std::size_t k = 0; k < m; ++k) {
      double ph = -pi * step / fs * double(k * k);
      chirp_out[k] = cf(float(std::cos(ph)), float(std::sin(ph)));
    }
    // núcleo h[k] = exp(+j pi step k^2 / fs) para -(n-1) .. m-1
    std::vector<cf> tmp(L, cf{});
    for (std::size_t k = 0; k < std::max(n, m); ++k) {
      double ph = pi * step / fs * double(k * k);
      cf v(float(std::cos(ph)), float(std::sin(ph)));
      if (k < m)
        tmp[k] = v;
      if (k > 0 && k < n)
        tmp[L - k] = v;
    }
    auto* t = reinterpret_cast<fftwf_complex*>(tmp.data());
    fftwf_plan p = fftwf_plan_dft_1d(int(L), t, h, FFTW_FORWARD, FFTW_ESTIMATE);
    fftwf_execute(p);
    fftwf_destroy_plan(p);
  }
  ~czt_segment() {
    fftwf_destroy_plan(fwd);
    fftwf_destroy_plan(inv);
    fftwf_free(a);
    fftwf_free(h);
  }
  void run(const float* xw, float* mag) {
    auto* A = reinterpret_cast<cf*>(a);
    auto* H = reinterpret_cast<cf*>(h);
    for (std::size_t k = 0; k < n; ++k) A[k] = xw[k] * chirp_in[k];
    for (std::size_t k = n; k < L; ++k) A[k] = cf{};
    fftwf_execute(fwd);
    for (std::size_t k = 0; k < L; ++k) A[k] *= H[k];
    fftwf_execute(inv);
    for (std::size_t k = 0; k < m; ++k) mag[k] = std::abs(A[k] * chirp_out[k]);
  }
};

template <class F>
double time_us(F&& f) {
  for (int i = 0; i < 3; ++i) f();  // calentamiento
  int reps = 0;
  auto t0 = clk::now();
  double el = 0;
  do {
    f();
    ++reps;
    el = std::chrono::duration<double>(clk::now() - t0).count();
  } while (el < 0.4 && reps < 2000);
  return 1e6 * el / reps;
}

}  // namespace

int main() {
  std::string line;
  std::cout << "escenario                          N      nfft  tramos  "
               "M_total    fft[ms]  czt[ms]  hibr[ms]\n";
  while (std::getline(std::cin, line)) {
    std::stringstream ss(line);
    std::string name, fs_s, n_s, nfft_s, ms_s, hf_s, hms_s;
    std::getline(ss, name, ';');
    std::getline(ss, fs_s, ';');
    std::getline(ss, n_s, ';');
    std::getline(ss, nfft_s, ';');
    std::getline(ss, ms_s, ';');
    std::getline(ss, hf_s, ';');
    std::getline(ss, hms_s, ';');
    const double fs = std::stod(fs_s);
    const std::size_t n = std::stoul(n_s), nfft = std::stoul(nfft_s);
    std::vector<std::size_t> ms;
    std::stringstream sm(ms_s);
    for (std::string t; std::getline(sm, t, ',');) ms.push_back(std::stoul(t));

    std::vector<float> xw(n);
    for (std::size_t k = 0; k < n; ++k) xw[k] = float(std::sin(0.01 * k));

    // --- FFT con relleno de ceros
    float* in = fftwf_alloc_real(nfft);
    fftwf_complex* out = fftwf_alloc_complex(nfft / 2 + 1);
    fftwf_plan pr = fftwf_plan_dft_r2c_1d(int(nfft), in, out, FFTW_MEASURE);
    std::vector<float> magf(nfft / 2 + 1);
    double t_fft = time_us([&] {
      std::copy(xw.begin(), xw.end(), in);
      std::fill(in + n, in + nfft, 0.0f);
      fftwf_execute(pr);
      auto* O = reinterpret_cast<cf*>(out);
      for (std::size_t k = 0; k < nfft / 2 + 1; ++k) magf[k] = std::abs(O[k]);
    });
    fftwf_destroy_plan(pr);
    fftwf_free(in);
    fftwf_free(out);

    // --- chirp-z por tramos
    std::vector<std::unique_ptr<czt_segment>> segs;
    std::size_t mtot = 0;
    for (std::size_t m : ms) {
      segs.push_back(std::make_unique<czt_segment>(n, m, 100.0, 0.5, fs));
      mtot += m;
    }
    std::vector<float> magc(mtot);
    double t_czt = time_us([&] {
      float* dst = magc.data();
      for (auto& s : segs) {
        s->run(xw.data(), dst);
        dst += s->m;
      }
    });

    // --- híbrido: FFT (si alguna celda la usa) + chirp-z en celdas angostas
    std::vector<std::unique_ptr<czt_segment>> hsegs;
    std::size_t htot = 0;
    if (hms_s != "-") {
      std::stringstream sh(hms_s);
      for (std::string t; std::getline(sh, t, ',');) {
        hsegs.push_back(
            std::make_unique<czt_segment>(n, std::stoul(t), 100.0, 0.5, fs));
        htot += hsegs.back()->m;
      }
    }
    std::vector<float> magh(htot);
    double t_h = time_us([&] {
      float* dst = magh.data();
      for (auto& s : hsegs) {
        s->run(xw.data(), dst);
        dst += s->m;
      }
    });
    if (hf_s == "1")
      t_h += t_fft;

    std::printf("%-32s %7zu %8zu %6zu %8zu %9.3f %8.3f %9.3f\n", name.c_str(),
                n, nfft, ms.size(), mtot, t_fft / 1e3, t_czt / 1e3, t_h / 1e3);
  }
  return 0;
}
