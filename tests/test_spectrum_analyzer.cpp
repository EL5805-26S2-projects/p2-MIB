/* Pruebas de aceptación del analizador de espectro por su interfaz, como
 * el arnés de evaluación: NFR-9 a NFR-12, NFR-15 y NFR-16 en una malla de
 * Fs, P y vistas lineales y logarítmicas, con un resumen del peor caso de
 * cada requisito.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #29 (M2-08). Malla fija de casos que exige el 100 %, tamaños
 * moderados para la suite con ASan, una línea de resumen por requisito
 * para el documento y las definiciones de scripts/analizador/
 * evaluar_nfr.py: decisiones 1 a 4 de #29, elegidas por Isaac a partir de
 * alternativas presentadas.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "dsp/frequency_grid.h"
#include "instruments/spectrum_analyzer.h"
#include "spectrum_test_support.h"

namespace {

using instruments::frequency_axis;
using instruments::spectrum_frame;
using instruments::spectrum_point;
using instruments::spectrum_settings;
using spectrum_test::db;
using spectrum_test::local_resolution;
using spectrum_test::make;
using spectrum_test::sinusoid;
using spectrum_test::timing_of;
using spectrum_test::tones;
using spectrum_test::view;

// ---------------------------------------------------------------------------
// The grid of cases
// ---------------------------------------------------------------------------

/// @brief One view of the grid at one F_s.
struct view_case {
  double fs;
  spectrum_settings settings;
  std::string name;
};

constexpr double SAMPLE_RATES[] = {16000.0, 44100.0, 48000.0, 96000.0};

/// @brief The views of the study at @p fs (scripts/analizador/
///        escenarios.py): linear wide, medium and narrow; logarithmic over
///        the whole band and over the middle of it.
std::vector<view_case> views_at(double fs, bool linear_only = false) {
  const double nyquist = fs / 2.0;
  std::vector<view_case> v = {
      {fs, view(1000, 0.0, nyquist), "lin 0-Fs/2 P=1000"},
      {fs, view(1000, 1000.0, 3000.0), "lin 1-3 kHz P=1000"},
      {fs, view(1000, 990.0, 1010.0), "lin 990-1010 Hz P=1000"},
  };
  if (!linear_only) {
    const std::size_t width = fs > 50000.0 ? 2000 : 1000;
    v.push_back({fs, view(width, 10.0, nyquist, frequency_axis::logarithmic),
                 "log 10 Hz-Fs/2 P=" + std::to_string(width)});
    const double high = std::min(10000.0, nyquist);
    v.push_back(
        {fs, view(500, 100.0, high, frequency_axis::logarithmic),
         "log 100 Hz-" + std::to_string(static_cast<int>(high)) + " Hz P=500"});
  }
  return v;
}

/// @brief Test tones go in [max(F1, 20 Hz), min(F2, 0.45 F_s)] (NFR-10).
struct tone_range {
  double low;
  double high;
};

tone_range range_of(const view_case& c) {
  return {std::max(c.settings.low_frequency, 20.0),
          std::min(c.settings.high_frequency, 0.45 * c.fs)};
}

/// @brief A frequency in @p r, uniform on the scale of the axis.
double random_frequency(std::mt19937& rng, tone_range r, frequency_axis axis) {
  std::uniform_real_distribution<double> u{0.0, 1.0};
  if (axis == frequency_axis::logarithmic) {
    return r.low * std::pow(r.high / r.low, u(rng));
  }
  return r.low + (r.high - r.low) * u(rng);
}

double random_phase(std::mt19937& rng) {
  return std::uniform_real_distribution<double>{0.0, 6.283185307179586}(rng);
}

/**
 * @brief The frame of a stationary signal: pushes one window plus one hop
 *        of @p sinusoids into @p analyzer and renders.
 *
 * The analyzer is reused between cases: the window of the frame lies
 * inside the samples just pushed, so earlier cases do not affect it.
 */
spectrum_frame frame_of(instruments::spectrum_analyzer& analyzer,
                        const view_case& c,
                        const std::vector<sinusoid>& sinusoids,
                        std::size_t& clock) {
  const auto t = timing_of(c.settings, c.fs);
  const std::size_t count = t.window_length + t.hop_length;
  const auto x = tones(sinusoids, c.fs, clock, count);
  clock += count;
  analyzer.push(x, x);
  spectrum_frame frame;
  EXPECT_TRUE(analyzer.render(frame));
  return frame;
}

std::vector<float> magnitudes(const std::vector<spectrum_point>& points) {
  std::vector<float> m(points.size());
  std::transform(points.begin(), points.end(), m.begin(),
                 [](const spectrum_point& p) { return p.magnitude; });
  return m;
}

/// @brief Index of the largest magnitude in [first, last], clamped.
std::size_t argmax(const std::vector<float>& m, std::ptrdiff_t first,
                   std::ptrdiff_t last) {
  const auto size = static_cast<std::ptrdiff_t>(m.size());
  first = std::clamp<std::ptrdiff_t>(first, 0, size - 1);
  last = std::clamp<std::ptrdiff_t>(last, 0, size - 1);
  return static_cast<std::size_t>(
      std::max_element(m.begin() + first, m.begin() + last + 1) - m.begin());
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

std::string where(const view_case& c, double f) {
  char text[96];
  std::snprintf(text, sizeof text, "%s, Fs %.0f, %.2f Hz", c.name.c_str(), c.fs,
                f);
  return text;
}

constexpr int TONES_PER_VIEW = 4;
constexpr int PAIRS_PER_VIEW = 2;
constexpr int ATTEMPTS = 50;

// ---------------------------------------------------------------------------
// NFR-10 and NFR-11: a stationary sinusoid
// ---------------------------------------------------------------------------

// NFR-10: a sinusoid of amplitude A shows 20 log10 A dBFS +-0.5 dB between
// 20 Hz and 0.45 F_s.  NFR-11: its maximum lies at most one point from the
// point nearest to its frequency.  As t_amplitude() of evaluar_nfr.py: the
// maximum is searched within 2 ΔFr of the frequency.
TEST(SpectrumAnalyzerAcceptance, Nfr10AmplitudeAndNfr11Frequency) {
  std::mt19937 rng{2910};
  summary nfr10;
  summary nfr11;
  for (const double fs : SAMPLE_RATES) {
    for (const auto& c : views_at(fs)) {
      auto analyzer = make(fs, c.settings);
      const auto grid = spectrum_test::grid_of(c.settings, fs);
      const auto points = grid.points();
      std::size_t clock = 0;
      for (int i = 0; i < TONES_PER_VIEW; ++i) {
        const double f = random_frequency(rng, range_of(c), c.settings.axis);
        const double a = std::exp(
            std::uniform_real_distribution<double>{std::log(0.01), 0.0}(rng));
        const auto frame =
            frame_of(*analyzer, c, {{a, f, random_phase(rng)}}, clock);
        const auto m = magnitudes(frame.points);
        const double dfr = local_resolution(grid, f);
        const std::size_t k0 = spectrum_test::nearest(grid, f);
        std::size_t k = k0;
        for (std::size_t j = 0; j < m.size(); ++j) {
          if (std::abs(points[j] - f) <= 2.0 * dfr && m[j] > m[k]) {
            k = j;
          }
        }
        const double err = db(m[k]) - db(a);
        const auto offset = static_cast<double>(k > k0 ? k - k0 : k0 - k);
        nfr10.add(std::abs(err) <= 0.5, std::abs(err), where(c, f));
        nfr11.add(offset <= 1.0, offset, where(c, f));
        EXPECT_LE(std::abs(err), 0.5) << where(c, f) << ", A = " << a;
        EXPECT_LE(offset, 1.0) << where(c, f);
      }
    }
  }
  nfr10.print("NFR-10", "peor |error|", "dB");
  nfr11.print("NFR-11", "peor distancia", "puntos");
}

// ---------------------------------------------------------------------------
// NFR-9: resolution
// ---------------------------------------------------------------------------

/// @brief Local maxima near @p ia and @p ib with a dip of at least 3 dB
///        between them; returns the dip in dB (two_peaks() of
///        evaluar_nfr.py), or -inf if there are not two maxima.
double dip_db(const std::vector<float>& m, std::size_t ia, std::size_t ib) {
  const auto a = static_cast<std::ptrdiff_t>(ia);
  const auto b = static_cast<std::ptrdiff_t>(ib);
  const std::size_t ka = argmax(m, a - 1, a + 1);
  const std::size_t kb = argmax(m, b - 1, b + 1);
  if (kb <= ka + 1) {
    return -std::numeric_limits<double>::infinity();
  }
  const float valley =
      *std::min_element(m.begin() + static_cast<std::ptrdiff_t>(ka),
                        m.begin() + static_cast<std::ptrdiff_t>(kb) + 1);
  return std::min(db(m[ka]), db(m[kb])) - db(valley);
}

// NFR-9: two equal sinusoids ΔFr apart show two maxima with a dip of at
// least 3 dB, ΔFr = max(4 δ, 2 Hz) with the local spacing δ.
TEST(SpectrumAnalyzerAcceptance, Nfr9Resolution) {
  std::mt19937 rng{299};
  summary nfr9;
  for (const double fs : SAMPLE_RATES) {
    for (const auto& c : views_at(fs)) {
      auto analyzer = make(fs, c.settings);
      const auto grid = spectrum_test::grid_of(c.settings, fs);
      const tone_range r = range_of(c);
      std::size_t clock = 0;
      for (int i = 0; i < PAIRS_PER_VIEW; ++i) {
        double fa = 0.0;
        double fb = r.high + 1.0;
        for (int attempt = 0; attempt < ATTEMPTS && fb > r.high; ++attempt) {
          fa = random_frequency(rng, r, c.settings.axis);
          fb = fa + local_resolution(grid, fa);
        }
        if (fb > r.high) {
          continue;  // no room for the pair in this view
        }
        const auto frame = frame_of(
            *analyzer, c,
            {{0.3, fa, random_phase(rng)}, {0.3, fb, random_phase(rng)}},
            clock);
        const double dip =
            dip_db(magnitudes(frame.points), spectrum_test::nearest(grid, fa),
                   spectrum_test::nearest(grid, fb));
        nfr9.add(dip >= 3.0, dip, where(c, fa), false);
        EXPECT_GE(dip, 3.0) << where(c, fa) << " and " << fb << " Hz";
      }
    }
  }
  nfr9.print("NFR-9", "menor caída", "dB");
}

// ---------------------------------------------------------------------------
// NFR-12: dynamic range
// ---------------------------------------------------------------------------

// NFR-12: next to a sinusoid of 0.5 FS, another 60 dB weaker, 10 to 20 ΔFr
// away, shows as a local maximum with an amplitude error of at most
// +-1 dB (t_dynamic() of evaluar_nfr.py).
TEST(SpectrumAnalyzerAcceptance, Nfr12DynamicRange) {
  std::mt19937 rng{2912};
  std::uniform_real_distribution<double> separation{10.0, 20.0};
  std::bernoulli_distribution above{0.5};
  const double weak = 0.5 * std::pow(10.0, -60.0 / 20.0);
  summary nfr12;
  for (const double fs : SAMPLE_RATES) {
    for (const auto& c : views_at(fs)) {
      auto analyzer = make(fs, c.settings);
      const auto grid = spectrum_test::grid_of(c.settings, fs);
      const tone_range r = range_of(c);
      std::size_t clock = 0;
      for (int i = 0; i < PAIRS_PER_VIEW; ++i) {
        double strong = 0.0;
        double fw = -1.0;
        for (int attempt = 0; attempt < ATTEMPTS && (fw < r.low || fw > r.high);
             ++attempt) {
          strong = random_frequency(rng, r, c.settings.axis);
          const double sep = separation(rng) * local_resolution(grid, strong);
          fw = above(rng) ? strong + sep : strong - sep;
        }
        if (fw < r.low || fw > r.high) {
          continue;  // the view is narrower than 10 ΔFr
        }
        const auto frame = frame_of(
            *analyzer, c,
            {{0.5, strong, random_phase(rng)}, {weak, fw, random_phase(rng)}},
            clock);
        const auto m = magnitudes(frame.points);
        const auto k =
            static_cast<std::ptrdiff_t>(spectrum_test::nearest(grid, fw));
        const auto last = static_cast<std::ptrdiff_t>(m.size()) - 2;
        const std::size_t kk = argmax(m, std::max<std::ptrdiff_t>(k - 1, 1),
                                      std::min(k + 1, last));
        const bool is_max = m[kk] >= m[kk - 1] && m[kk] >= m[kk + 1];
        const double err = db(m[kk]) - db(weak);
        const bool ok = is_max && std::abs(err) <= 1.0;
        nfr12.add(ok, std::abs(err), where(c, fw));
        EXPECT_TRUE(is_max) << where(c, fw);
        EXPECT_LE(std::abs(err), 1.0) << where(c, fw);
      }
    }
  }
  nfr12.print("NFR-12", "peor |error|", "dB");
}

// ---------------------------------------------------------------------------
// NFR-15: reaction time
// ---------------------------------------------------------------------------

// NFR-15: with a linear axis, the magnitude at a sinusoid that appears
// stays within +-1 dB of its final value from 3 / ΔFr + 0.1 s after it
// appears, in signal time; the sinusoid appears at the start and after
// the history filled, at a random point of one hop (t_reaction() of
// evaluar_nfr.py).
TEST(SpectrumAnalyzerAcceptance, Nfr15ReactionTime) {
  std::mt19937 rng{2915};
  summary nfr15;
  for (const double fs : SAMPLE_RATES) {
    for (const auto& c : views_at(fs, true)) {
      const auto grid = spectrum_test::grid_of(c.settings, fs);
      const auto t = timing_of(c.settings, fs);
      std::uniform_real_distribution<double> within_hop{0.0, t.hop_seconds};
      const double f = random_frequency(rng, range_of(c), c.settings.axis);
      const double limit = 3.0 / local_resolution(grid, f) + 0.1;
      const std::size_t k = spectrum_test::nearest(grid, f);
      for (const double onset_s : {0.0, t.window_seconds + within_hop(rng)}) {
        const auto onset = static_cast<std::size_t>(onset_s * fs);
        const auto total = static_cast<std::size_t>(
            (onset_s + limit + 2.0 * t.window_seconds) * fs);
        auto analyzer = make(fs, c.settings);
        const double phase = random_phase(rng);
        std::vector<std::pair<double, double>> level;  // (s after onset, dB)
        spectrum_frame frame;
        for (std::size_t i = 0; i < total; i += t.hop_length) {
          const std::size_t n = std::min(t.hop_length, total - i);
          const auto x = tones({{0.5, f, phase}}, fs, i, n, onset);
          analyzer->push(x, x);
          if (analyzer->render(frame)) {
            level.emplace_back(static_cast<double>(i + n) / fs - onset_s,
                               db(frame.points[k].magnitude));
          }
        }
        ASSERT_FALSE(level.empty());
        const double final_db = level.back().second;
        double settled = level.front().first;
        for (const auto& [time, value] : level) {
          if (std::abs(value - final_db) > 1.0) {
            settled = time + t.hop_seconds;
          }
        }
        const double margin = limit - settled;
        nfr15.add(margin >= 0.0, 1e3 * margin,
                  where(c, f) + (onset == 0 ? ", desde el inicio" : ""), false);
        EXPECT_GE(margin, 0.0) << where(c, f) << ", onset " << onset_s;
      }
    }
  }
  nfr15.print("NFR-15", "menor margen", "ms");
}

// ---------------------------------------------------------------------------
// NFR-16: frame period
// ---------------------------------------------------------------------------

// NFR-16: with the trigger off, a frame per 100 ms of signal or less, with
// blocks of 64, 480 and 2048 samples, as the oscilloscope's acceptance
// test.  Measured from the start of the signal, while the history fills.
TEST(SpectrumAnalyzerAcceptance, Nfr16FramePeriod) {
  summary nfr16;
  for (const double fs : {44100.0, 96000.0}) {
    auto views = views_at(fs);
    for (const auto& c : views) {
      for (const std::size_t block : {64U, 480U, 2048U}) {
        auto analyzer = make(fs, c.settings);
        const auto total = static_cast<std::size_t>(1.0 * fs);
        const auto x = spectrum_test::tone(0.5, 1000.0, fs, 0, total);
        spectrum_frame frame;
        std::size_t last = 0;  // the signal starts with no frame
        std::size_t frames = 0;
        double worst = 0.0;
        for (std::size_t i = 0; i < total; i += block) {
          const std::size_t n = std::min(block, total - i);
          const auto chunk = std::span(x).subspan(i, n);
          analyzer->push(chunk, chunk);
          if (analyzer->render(frame)) {
            worst =
                std::max(worst, 1e3 * static_cast<double>(i + n - last) / fs);
            last = i + n;
            ++frames;
          }
        }
        const std::string w = c.name + ", Fs " +
                              std::to_string(static_cast<int>(fs)) +
                              ", bloques de " + std::to_string(block);
        nfr16.add(frames > 0 && worst <= 100.0, worst, w);
        EXPECT_GT(frames, 0U) << w;
        EXPECT_LE(worst, 100.0) << w;
      }
    }
  }
  nfr16.print("NFR-16", "mayor separación", "ms");
}

}  // namespace
