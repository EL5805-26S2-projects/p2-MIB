/* Datos de las gráficas 1 a 3 del informe, calculados con cuadros del
 * analizador de espectro del grupo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54 y #55, ver include/report/spectrum_analyzer_figures.h.  Las
 * definiciones de la caída (NFR-9) y del error de amplitud (NFR-10) son
 * las de tests/test_spectrum_analyzer.cpp, y la medición de H la de
 * tests/test_equalizer_design.cpp, para que las gráficas muestren lo mismo
 * que verifican las pruebas de aceptación.
 */

/**
 * @file spectrum_analyzer_figures.cpp
 * @brief Implementation of the report figure data.
 */

#include "report/spectrum_analyzer_figures.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <memory>
#include <numbers>
#include <numeric>
#include <random>
#include <stdexcept>

#include "dsp/equalizer_design.h"
#include "dsp/frequency_grid.h"
#include "instruments/factory.h"
#include "instruments/spectrum_analyzer_policy.h"

namespace report {

namespace {

/// Samples per call to dsp::equalizer::process().
constexpr std::size_t EQ_BLOCK = 256;
/// Silence that lets the equalizer's cross-fade finish, in seconds.
constexpr double EQ_ENGAGE_SECONDS = 0.1;
/// Phase of every sinusoid, in radians (as the acceptance tests).
constexpr double TONE_PHASE = 0.4;
/// Half width of the zoom of graph 1, in units of ΔFr.
constexpr double ZOOM_RESOLUTIONS = 4.0;
/// The amplitude error is searched within this many ΔFr of the tone.
constexpr double SEARCH_RESOLUTIONS = 2.0;
/// Magnitudes below this floor are shown at it, so zero stays finite.
constexpr double MAGNITUDE_FLOOR = 1e-12;
constexpr double DB_PER_DECADE = 20.0;
constexpr double DEGREES_PER_HALF_TURN = 180.0;
constexpr double TWO_PI = 2.0 * std::numbers::pi;

struct sinusoid {
  double amplitude;
  double frequency;
};

instruments::spectrum_settings settings_of(
    const figure_view& view, instruments::spectrum_quantity quantity) {
  instruments::spectrum_settings s;
  s.width = view.width;
  s.low_frequency = view.low_frequency;
  s.high_frequency = view.high_frequency;
  s.axis = view.axis;
  s.quantity = quantity;
  return s;
}

dsp::frequency_grid grid_of(const figure_view& view) {
  return dsp::frequency_grid{
      dsp::view_of(settings_of(view, instruments::spectrum_quantity::input)),
      view.sample_rate};
}

std::unique_ptr<instruments::spectrum_analyzer> make_analyzer(
    const figure_view& view, instruments::spectrum_quantity quantity) {
  auto analyzer = instruments::make_spectrum_analyzer();
  analyzer->prepare(view.sample_rate);
  analyzer->configure(settings_of(view, quantity));
  return analyzer;
}

std::size_t nearest(const dsp::frequency_grid& grid, double f) {
  const auto points = grid.points();
  std::size_t best = 0;
  for (std::size_t k = 1; k < points.size(); ++k) {
    if (std::abs(points[k] - f) < std::abs(points[best] - f)) {
      best = k;
    }
  }
  return best;
}

/// ΔFr = max(4 δ, 2 Hz) with the spacing δ of the point nearest to @p f.
double local_resolution(const dsp::frequency_grid& grid, double f) {
  namespace policy = instruments::spectrum_analyzer_policy;
  return std::max(
      policy::SPACINGS_PER_RESOLUTION * grid.spacing()[nearest(grid, f)],
      policy::MIN_RESOLUTION_HZ);
}

double to_db(double x) {
  return DB_PER_DECADE * std::log10(std::max(x, MAGNITUDE_FLOOR));
}

/**
 * @brief The frame of a stationary signal: one window plus one hop of
 *        @p sinusoids, pushed into a fresh analyzer of @p view.
 */
instruments::spectrum_frame stationary_frame(
    const figure_view& view, const std::vector<sinusoid>& sinusoids) {
  const auto t =
      instruments::spectrum_analyzer_policy::timing_for(grid_of(view));
  std::vector<float> x(t.window_length + t.hop_length);
  for (std::size_t n = 0; n < x.size(); ++n) {
    double v = 0.0;
    for (const sinusoid& s : sinusoids) {
      const double turns =
          s.frequency * static_cast<double>(n) / view.sample_rate;
      v += s.amplitude * std::cos((TWO_PI * turns) + TONE_PHASE);
    }
    x[n] = static_cast<float>(v);
  }
  auto analyzer = make_analyzer(view, instruments::spectrum_quantity::input);
  analyzer->push(x, x);
  instruments::spectrum_frame frame;
  if (!analyzer->render(frame)) {
    throw std::runtime_error("report: the analyzer produced no frame");
  }
  return frame;
}

/// Index of the largest magnitude of @p rows in [first, last], clamped.
std::size_t argmax(const std::vector<spectrum_row>& rows, std::ptrdiff_t first,
                   std::ptrdiff_t last) {
  const auto size = static_cast<std::ptrdiff_t>(rows.size());
  first = std::clamp<std::ptrdiff_t>(first, 0, size - 1);
  last = std::clamp<std::ptrdiff_t>(last, 0, size - 1);
  const auto by_magnitude = [](const spectrum_row& a, const spectrum_row& b) {
    return a.magnitude_db < b.magnitude_db;
  };
  return static_cast<std::size_t>(std::max_element(rows.begin() + first,
                                                   rows.begin() + last + 1,
                                                   by_magnitude) -
                                  rows.begin());
}

/**
 * @brief Drop between the maxima near points @p ia and @p ib, in dB
 *        (dip_db() of the acceptance test); -inf without two maxima.
 */
double dip_between(const std::vector<spectrum_row>& rows, std::size_t ia,
                   std::size_t ib) {
  const auto a = static_cast<std::ptrdiff_t>(ia);
  const auto b = static_cast<std::ptrdiff_t>(ib);
  const std::size_t ka = argmax(rows, a - 1, a + 1);
  const std::size_t kb = argmax(rows, b - 1, b + 1);
  if (kb <= ka + 1) {
    return -std::numeric_limits<double>::infinity();
  }
  double valley = rows[ka].magnitude_db;
  for (std::size_t k = ka; k <= kb; ++k) {
    valley = std::min(valley, rows[k].magnitude_db);
  }
  return std::min(rows[ka].magnitude_db, rows[kb].magnitude_db) - valley;
}

std::vector<spectrum_row> rows_of(const instruments::spectrum_frame& frame) {
  std::vector<spectrum_row> rows(frame.points.size());
  std::ranges::transform(
      frame.points, rows.begin(), [](const instruments::spectrum_point& p) {
        return spectrum_row{.frequency = p.frequency,
                            .magnitude_db = to_db(p.magnitude)};
      });
  return rows;
}

}  // namespace

tone_pair_figure tone_pair(const figure_view& view) {
  if (view.axis != instruments::frequency_axis::linear) {
    throw std::invalid_argument("report: graph 1 uses a linear axis");
  }
  const auto grid = grid_of(view);
  const double centre = std::midpoint(view.low_frequency, view.high_frequency);
  tone_pair_figure figure;
  // Halfway below the centre, so the pair is centred in the view.
  figure.first_hz =
      std::midpoint(centre - local_resolution(grid, centre), centre);
  figure.resolution_hz = local_resolution(grid, figure.first_hz);
  figure.second_hz = figure.first_hz + figure.resolution_hz;
  figure.rows = rows_of(
      stationary_frame(view, {{TONE_PAIR_AMPLITUDE, figure.first_hz},
                              {TONE_PAIR_AMPLITUDE, figure.second_hz}}));
  figure.dip_db = dip_between(figure.rows, nearest(grid, figure.first_hz),
                              nearest(grid, figure.second_hz));
  const double half = ZOOM_RESOLUTIONS * figure.resolution_hz;
  figure.zoom_low = std::max(view.low_frequency, figure.first_hz - half);
  figure.zoom_high = std::min(view.high_frequency, figure.second_hz + half);
  return figure;
}

double amplitude_error_db(const figure_view& view, double f, double amplitude) {
  const auto grid = grid_of(view);
  const auto frame = stationary_frame(view, {{amplitude, f}});
  const double reach = SEARCH_RESOLUTIONS * local_resolution(grid, f);
  float largest = 0.0F;
  for (const instruments::spectrum_point& p : frame.points) {
    if (std::abs(p.frequency - f) <= reach) {
      largest = std::max(largest, p.magnitude);
    }
  }
  return to_db(largest) - to_db(amplitude);
}

amplitude_sweep_figure amplitude_sweep(const figure_view& view,
                                       std::size_t first_point,
                                       std::size_t intervals,
                                       std::size_t steps) {
  const auto grid = grid_of(view);
  const auto points = grid.points();
  if (intervals == 0 || steps == 0 ||
      first_point + intervals >= points.size()) {
    throw std::invalid_argument("report: the sweep leaves the axis");
  }
  amplitude_sweep_figure figure;
  figure.axis_points.assign(
      points.begin() + static_cast<std::ptrdiff_t>(first_point),
      points.begin() +
          static_cast<std::ptrdiff_t>(first_point + intervals + 1));
  const double low = figure.axis_points.front();
  const double high = figure.axis_points.back();
  const std::size_t tones = (intervals * steps) + 1;
  for (std::size_t i = 0; i < tones; ++i) {
    const double fraction =
        static_cast<double>(i) / static_cast<double>(tones - 1);
    const double f = low + ((high - low) * fraction);
    figure.rows.push_back(
        {.frequency = f,
         .error_db = amplitude_error_db(view, f, SWEEP_AMPLITUDE)});
  }
  return figure;
}

namespace {

/// White noise of @p deviation FS, @p count samples, from @p seed.
std::vector<float> white_noise(std::size_t count, unsigned seed) {
  std::mt19937 rng(seed);
  std::normal_distribution<float> noise(0.0F, NOISE_DEVIATION);
  std::vector<float> x(count);
  for (float& v : x) {
    v = noise(rng);
  }
  return x;
}

/// @p x through a prepared, fully engaged dsp::equalizer with @p gains.
std::vector<float> equalized(const std::vector<float>& x, band_gains gains,
                             std::size_t sample_rate) {
  dsp::equalizer<float> eq;
  eq.prepare(sample_rate, EQ_BLOCK);
  for (std::size_t band = 0; band < dsp::EQ_NUM_BANDS; ++band) {
    eq.set_band_gain_db(band, gains[band]);
  }
  eq.set_enabled(true);
  const auto engage = static_cast<std::size_t>(
      EQ_ENGAGE_SECONDS * static_cast<double>(sample_rate));
  std::vector<float> silence(engage, 0.0F);
  std::vector<float> y(x.size());
  for (const bool warm_up : {true, false}) {
    const std::vector<float>& in = warm_up ? silence : x;
    std::span<float> out = warm_up ? std::span<float>(silence) : y;
    for (std::size_t i = 0; i < in.size(); i += EQ_BLOCK) {
      const std::size_t count = std::min(EQ_BLOCK, in.size() - i);
      eq.process(std::span<const float>(in).subspan(i, count),
                 out.subspan(i, count));
    }
  }
  return y;
}

double degrees_of(std::complex<double> h) {
  return std::arg(h) * DEGREES_PER_HALF_TURN / std::numbers::pi;
}

}  // namespace

std::vector<response_row> equalizer_response(const figure_view& view,
                                             band_gains gains, double seconds,
                                             unsigned seed) {
  const auto fs = static_cast<std::size_t>(view.sample_rate);
  const auto x =
      white_noise(static_cast<std::size_t>(seconds * view.sample_rate), seed);
  const auto y = equalized(x, gains, fs);
  auto analyzer = make_analyzer(view, instruments::spectrum_quantity::response);
  analyzer->push(x, y);
  instruments::spectrum_frame frame;
  if (!analyzer->render(frame)) {
    throw std::runtime_error("report: the analyzer produced no H frame");
  }
  std::vector<double> f(frame.points.size());
  std::ranges::transform(frame.points, f.begin(),
                         [](const auto& p) { return p.frequency; });
  std::vector<std::complex<double>> h(f.size());
  dsp::equalizer_design::response(gains, view.sample_rate, f, h);
  std::vector<response_row> rows(f.size());
  for (std::size_t k = 0; k < f.size(); ++k) {
    const auto& p = frame.points[k];
    rows[k] = {.frequency = f[k],
               .measured_db = to_db(p.magnitude),
               .measured_degrees = static_cast<double>(p.phase),
               .theory_db = to_db(std::abs(h[k])),
               .theory_degrees = degrees_of(h[k])};
  }
  return rows;
}

}  // namespace report
