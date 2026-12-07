/* Funciones auxiliares de las pruebas del analizador: señales de prueba,
 * ajustes de vista, ventana y avance de una vista, punto más cercano y
 * resolución local.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #29, decisión 4: que test_spectrum_frames.cpp y
 * test_spectrum_analyzer.cpp compartan estas funciones en lugar de
 * repetirlas (DRY), con las definiciones de scripts/analizador/
 * evaluar_nfr.py.
 *
 * Modificación: grid_of() construye la vista con dsp::view_of().
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27: una sola conversión de los ajustes a la vista (SSOT),
 * la misma que usan el analizador y la navegación de frecuencias.
 *
 * Modificación: summary, traída de test_spectrum_analyzer.cpp.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32: las pruebas de la fase (test_spectrum_phase.cpp) usan el
 * mismo resumen de casos (DRY).
 */

/**
 * @file spectrum_test_support.h
 * @brief Helpers shared by the spectrum analyzer tests.
 */

#ifndef TESTS_SPECTRUM_TEST_SUPPORT_H
#define TESTS_SPECTRUM_TEST_SUPPORT_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include "dsp/frequency_grid.h"
#include "instruments/factory.h"
#include "instruments/spectrum_analyzer.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace spectrum_test {

/// @brief One sinusoid: amplitude * cos(2 pi frequency n / F_s + phase).
struct sinusoid {
  double amplitude;
  double frequency;
  double phase = 0.4;
};

/**
 * @brief Samples n = first ... first + count - 1 of the sum of
 *        @p sinusoids at @p fs; zero before sample @p onset.
 */
inline std::vector<float> tones(const std::vector<sinusoid>& sinusoids,
                                double fs, std::size_t first, std::size_t count,
                                std::size_t onset = 0) {
  std::vector<float> x(count, 0.0F);
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t n = first + i;
    if (n < onset) {
      continue;
    }
    double v = 0.0;
    for (const sinusoid& s : sinusoids) {
      v += s.amplitude * std::cos(2.0 * std::numbers::pi * s.frequency *
                                      static_cast<double>(n) / fs +
                                  s.phase);
    }
    x[i] = static_cast<float>(v);
  }
  return x;
}

/// @brief One sinusoid; see tones().
inline std::vector<float> tone(double amplitude, double f, double fs,
                               std::size_t first, std::size_t count,
                               std::size_t onset = 0, double phase = 0.4) {
  return tones({{amplitude, f, phase}}, fs, first, count, onset);
}

/// @brief Settings with the view [@p low, @p high] of @p width points.
inline instruments::spectrum_settings view(
    std::size_t width, double low, double high,
    instruments::frequency_axis axis = instruments::frequency_axis::linear,
    instruments::spectrum_quantity quantity =
        instruments::spectrum_quantity::input) {
  instruments::spectrum_settings s;
  s.width = width;
  s.low_frequency = low;
  s.high_frequency = high;
  s.axis = axis;
  s.quantity = quantity;
  return s;
}

/// @brief The cells of the view of @p s at @p fs, as the analyzer builds
///        them.
inline dsp::frequency_grid grid_of(const instruments::spectrum_settings& s,
                                   double fs) {
  return dsp::frequency_grid{dsp::view_of(s), fs};
}

/// @brief Window and hop of @p s at @p fs, as the analyzer computes them.
inline instruments::spectrum_analyzer_policy::timing timing_of(
    const instruments::spectrum_settings& s, double fs) {
  return instruments::spectrum_analyzer_policy::timing_for(grid_of(s, fs));
}

/// @brief Index of the point nearest to @p f.
inline std::size_t nearest(
    const std::vector<instruments::spectrum_point>& points, double f) {
  std::size_t best = 0;
  for (std::size_t k = 1; k < points.size(); ++k) {
    if (std::abs(points[k].frequency - f) <
        std::abs(points[best].frequency - f)) {
      best = k;
    }
  }
  return best;
}

/// @brief Index of the point of @p grid nearest to @p f.
inline std::size_t nearest(const dsp::frequency_grid& grid, double f) {
  const auto p = grid.points();
  std::size_t best = 0;
  for (std::size_t k = 1; k < p.size(); ++k) {
    if (std::abs(p[k] - f) < std::abs(p[best] - f)) {
      best = k;
    }
  }
  return best;
}

/// @brief ΔFr at @p f: max(4 δ, 2 Hz) with the local spacing δ of the
///        point nearest to @p f (NFR-9; local_dfr() of evaluar_nfr.py).
inline double local_resolution(const dsp::frequency_grid& grid, double f) {
  return std::max(4.0 * grid.spacing()[nearest(grid, f)], 2.0);
}

/// @brief 20 log10(x), with a floor so that zero gives a finite value.
inline double db(double x) {
  return 20.0 * std::log10(std::max(x, 1e-12));
}

/// @brief An analyzer from the factory, prepared at @p fs and configured.
inline std::unique_ptr<instruments::spectrum_analyzer> make(
    double fs, const instruments::spectrum_settings& s) {
  auto analyzer = instruments::make_spectrum_analyzer();
  analyzer->prepare(fs);
  analyzer->configure(s);
  return analyzer;
}

/// @brief Worst value of a requirement over its cases, for the summary.
struct summary {
  std::size_t cases = 0;
  std::size_t passed = 0;
  double worst = 0.0;
  std::string worst_case;

  void add(bool ok, double value, const std::string& where,
           bool larger_is_worse = true) {
    ++cases;
    passed += ok ? 1 : 0;
    if (cases == 1 || (larger_is_worse ? value > worst : value < worst)) {
      worst = value;
      worst_case = where;
    }
  }

  void print(const char* requirement, const char* what,
             const char* unit) const {
    std::printf("[ RESUMEN  ] %s: %zu de %zu casos cumplen; %s %.3f %s (%s)\n",
                requirement, passed, cases, what, worst, unit,
                worst_case.c_str());
  }
};

}  // namespace spectrum_test

#endif  // TESTS_SPECTRUM_TEST_SUPPORT_H
