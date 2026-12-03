/* Pruebas de aceptación de la respuesta H por la interfaz del analizador:
 * CE-3 (misma señal en ambos canales), NFR-14 con ruido blanco a través de
 * sistemas conocidos en una malla de Fs y vistas, producción de cuadros y
 * H con disparo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #33 (M3-03, FR-11, NFR-14): plan de pruebas acordado antes
 * de implementar; como el arnés, acepta el 90 % de los casos y resume el
 * peor.
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "dsp/trigger_phase.h"
#include "instruments/spectrum_analyzer.h"
#include "spectrum_test_support.h"

namespace {

using instruments::frequency_axis;
using instruments::spectrum_analyzer;
using instruments::spectrum_frame;
using instruments::spectrum_quantity;
using instruments::spectrum_settings;
using instruments::spectrum_trigger_mode;
using spectrum_test::make;
using spectrum_test::summary;

using cd = std::complex<double>;
constexpr double PI = std::numbers::pi;
constexpr std::size_t BLOCK = 4096;

std::vector<float> white_noise(std::size_t count, unsigned seed) {
  std::mt19937 rng(seed);
  std::normal_distribution<float> g(0.0F, 0.1F);
  std::vector<float> x(count);
  for (float& v : x) {
    v = g(rng);
  }
  return x;
}

/// A known LTI system: its output and its response at w (rad/sample).
struct lti_system {
  const char* name;
  std::function<std::vector<float>(const std::vector<float>&, double)> apply;
  std::function<cd(double, double)> response;  // (w, F_s)
};

/// Delay of 9.5 ms with gain 0.8: the impulse response is 9.5 ms long.
lti_system delay_system() {
  const auto lag = [](double fs) {
    return static_cast<std::size_t>(std::lround(0.0095 * fs));
  };
  return {"retardo 9,5 ms",
          [lag](const std::vector<float>& x, double fs) {
            std::vector<float> y(x.size(), 0.0F);
            const std::size_t d = lag(fs);
            for (std::size_t n = d; n < x.size(); ++n) {
              y[n] = 0.8F * x[n - d];
            }
            return y;
          },
          [lag](double w, double fs) {
            return 0.8 * std::polar(1.0, -w * static_cast<double>(lag(fs)));
          }};
}

/// Peaking biquad at 1 kHz, +6 dB, Q = 2 (RBJ cookbook).
lti_system peaking_system() {
  const auto coefficients = [](double fs) {
    const double a = std::pow(10.0, 6.0 / 40.0);
    const double w0 = 2.0 * PI * 1000.0 / fs;
    const double alpha = std::sin(w0) / (2.0 * 2.0);
    return std::vector<double>{1 + (alpha * a),   -2 * std::cos(w0),
                               1 - (alpha * a),   1 + (alpha / a),
                               -2 * std::cos(w0), 1 - (alpha / a)};
  };
  return {"pico 1 kHz +6 dB",
          [coefficients](const std::vector<float>& x, double fs) {
            const auto c = coefficients(fs);
            std::vector<float> y(x.size());
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            for (std::size_t n = 0; n < x.size(); ++n) {
              const double v = ((c[0] * x[n]) + (c[1] * x1) + (c[2] * x2) -
                                (c[4] * y1) - (c[5] * y2)) /
                               c[3];
              x2 = x1;
              x1 = x[n];
              y2 = y1;
              y1 = v;
              y[n] = static_cast<float>(v);
            }
            return y;
          },
          [coefficients](double w, double fs) {
            const auto c = coefficients(fs);
            const cd z1 = std::polar(1.0, -w);
            const cd z2 = z1 * z1;
            return (c[0] + (c[1] * z1) + (c[2] * z2)) /
                   (c[3] + (c[4] * z1) + (c[5] * z2));
          }};
}

/// Settings of a view showing H with the trigger off.
spectrum_settings response_view(double low, double high, frequency_axis axis) {
  return spectrum_test::view(1000, low, high, axis,
                             spectrum_quantity::response);
}

/// Pushes x into A and y into B in blocks, rendering after each; returns
/// the last frame handed over (empty points if none).
spectrum_frame last_frame(spectrum_analyzer& analyzer,
                          const std::vector<float>& x,
                          const std::vector<float>& y) {
  spectrum_frame frame;
  spectrum_frame last;
  for (std::size_t i = 0; i < x.size(); i += BLOCK) {
    const std::size_t count = std::min(BLOCK, x.size() - i);
    analyzer.push(std::span<const float>(x).subspan(i, count),
                  std::span<const float>(y).subspan(i, count));
    if (analyzer.render(frame)) {
      last = frame;
    }
  }
  return last;
}

struct view_case {
  const char* name;
  double low;
  double high;  ///< Negative: F_s / 2.
  frequency_axis axis;
};

constexpr view_case VIEWS[] = {
    {"lin 0-Fs/2", 0.0, -1.0, frequency_axis::linear},
    {"lin 0-5 kHz", 0.0, 5000.0, frequency_axis::linear},
    {"log 10-Fs/2", 10.0, -1.0, frequency_axis::logarithmic},
};

TEST(SpectrumResponse, SameSignalInBothChannelsIsUnity) {
  for (const double fs : {44100.0, 48000.0, 96000.0}) {
    SCOPED_TRACE(testing::Message() << "F_s = " << fs);
    auto analyzer =
        make(fs, response_view(0.0, fs / 2.0, frequency_axis::linear));
    const auto x = white_noise(static_cast<std::size_t>(fs), 1);
    const auto frame = last_frame(*analyzer, x, x);
    ASSERT_FALSE(frame.points.empty());
    EXPECT_TRUE(frame.phase_valid);
    for (const auto& p : frame.points) {
      ASSERT_LE(std::abs(spectrum_test::db(p.magnitude)), 3.0) << p.frequency;
    }
  }
}

/// Worst errors of one frame against the system, on the points between
/// 50 Hz and 0.45 F_s where the gain exceeds -20 dB (NFR-14).
std::pair<double, double> worst_errors(const spectrum_frame& frame,
                                       const lti_system& system, double fs) {
  double db = 0.0;
  double degrees = 0.0;
  for (const auto& p : frame.points) {
    if (p.frequency < 50.0 || p.frequency > 0.45 * fs) {
      continue;
    }
    const cd truth = system.response(2.0 * PI * p.frequency / fs, fs);
    if (20.0 * std::log10(std::abs(truth)) < -20.0) {
      continue;
    }
    db = std::max(db, std::abs(spectrum_test::db(p.magnitude) -
                               spectrum_test::db(std::abs(truth))));
    degrees = std::max(
        degrees, std::abs(dsp::wrap_degrees(static_cast<double>(p.phase) -
                                            (std::arg(truth) * 180.0 / PI))));
  }
  return {db, degrees};
}

std::string where(const lti_system& s, const view_case& v, double fs) {
  char text[96];
  std::snprintf(text, sizeof text, "%s, %s, Fs %.0f", s.name, v.name, fs);
  return text;
}

// NFR-14: 5 s of white noise through systems whose impulse response is
// shorter than 10 ms; the delay is the worst case for the alignment of the
// windows of A and B (see spectrum_analyzer_policy::
// MIN_RESPONSE_WINDOW_SECONDS).
TEST(SpectrumResponse, KnownSystemsWithinTolerance) {
  summary gain;
  summary phase;
  for (const double fs : {44100.0, 48000.0, 96000.0}) {
    const auto x = white_noise(static_cast<std::size_t>(5.0 * fs), 7);
    for (const lti_system& system : {delay_system(), peaking_system()}) {
      const auto y = system.apply(x, fs);
      for (const view_case& v : VIEWS) {
        const double high = v.high < 0.0 ? fs / 2.0 : v.high;
        auto analyzer = make(fs, response_view(v.low, high, v.axis));
        const auto frame = last_frame(*analyzer, x, y);
        ASSERT_FALSE(frame.points.empty()) << where(system, v, fs);
        const auto [db, degrees] = worst_errors(frame, system, fs);
        gain.add(db <= 0.5, db, where(system, v, fs));
        phase.add(degrees <= 5.0, degrees, where(system, v, fs));
      }
    }
  }
  gain.print("NFR-14 (magnitud)", "peor |error|", "dB");
  phase.print("NFR-14 (fase)", "peor |error|", "grados");
  EXPECT_GE(static_cast<double>(gain.passed),
            0.9 * static_cast<double>(gain.cases));
  EXPECT_GE(static_cast<double>(phase.passed),
            0.9 * static_cast<double>(phase.cases));
}

// NFR-16 for H: with the trigger off, a new frame every 100 ms of signal or
// less once the first window is complete.
TEST(SpectrumResponse, FramesAtLeastEveryHundredMilliseconds) {
  const double fs = 48000.0;
  auto analyzer =
      make(fs, response_view(0.0, fs / 2.0, frequency_axis::linear));
  const auto x = white_noise(static_cast<std::size_t>(2.0 * fs), 3);
  spectrum_frame frame;
  std::size_t last = 0;
  std::size_t frames = 0;
  for (std::size_t i = 0; i < x.size(); i += 1024) {
    const auto block = std::span<const float>(x).subspan(
        i, std::min<std::size_t>(1024, x.size() - i));
    analyzer->push(block, block);
    if (analyzer->render(frame)) {
      const std::size_t pushed = i + block.size();
      if (frames > 0) {
        EXPECT_LE(static_cast<double>(pushed - last), 0.1 * fs) << i;
      }
      last = pushed;
      ++frames;
      EXPECT_FALSE(frame.triggered);
    }
  }
  EXPECT_GT(frames, 15U);
}

TEST(SpectrumResponse, TriggeredFramesStillShowThePhase) {
  const double fs = 48000.0;
  auto s = response_view(0.0, fs / 2.0, frequency_axis::linear);
  s.trigger_mode = spectrum_trigger_mode::normal;
  auto analyzer = make(fs, s);
  const auto x = white_noise(static_cast<std::size_t>(2.0 * fs), 9);
  const auto y = delay_system().apply(x, fs);
  const auto frame = last_frame(*analyzer, x, y);
  ASSERT_FALSE(frame.points.empty());
  EXPECT_TRUE(frame.triggered);
  EXPECT_TRUE(frame.phase_valid);
}

}  // namespace
