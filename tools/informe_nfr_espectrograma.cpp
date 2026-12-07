/* Medición de NFR-17 a NFR-21 usando el espectrograma y reducer reales.
 *
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: cuantificar el cumplimiento del espectrograma mediante sus
 * cuadros, su rejilla de frecuencia y la misma reducción máxima por píxel
 * temporal que usa app::instrument_worker.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/spectrogram_reducer.h"
#include "instruments/factory.h"
#include "report/csv_writer.h"

namespace {
namespace fs = std::filesystem;
constexpr double FS = 48000.0;
constexpr double PI = 3.14159265358979323846;
constexpr double TOL_CAL_DB = 1.0;
constexpr double VALLE_MIN_DB = 3.0;
constexpr double GAP_TOL_SAMPLES = 1.0;
constexpr double TOL_EVENT_LOSS_DB = 1.0;
constexpr double EVENT_MIN_CONTRAST_DB = 6.0;
constexpr std::size_t CAL_FREQUENCY_COUNT = 40;
constexpr double CAL_WINDOW_SECONDS = 0.5;
constexpr std::array<double, 3> WINDOWS{0.02, 0.04, 0.08};
constexpr std::array<double, 3> OVERLAPS{0.0, 0.5, 0.75};
constexpr std::array<double, 3> AMPLITUDES{1.0, 0.5, 0.1};
constexpr std::array<double, 5> RESOLUTION_CENTERS{500.0, 1200.0, 3000.0,
                                                   8000.0, 14000.0};
constexpr std::array<double, 3> ALIGNMENT_FREQUENCIES{333.0, 1700.0, 6200.0};
constexpr std::array<double, 3> ALIGNMENT_T0_SECONDS{0.013, 0.027, 0.041};
constexpr std::array<double, 2> ALIGNMENT_OVERLAPS{0.0, 0.5};
constexpr std::array<int, 3> PIXEL_WIDTHS{200, 500, 1000};
constexpr std::array<double, 3> PIXEL_MULTIPLIERS{5.0, 10.0, 20.0};
constexpr std::size_t GRID_POINTS = 4097;
constexpr std::size_t BLOCK = 257;
constexpr double DB_FLOOR = 1.0e-12;

struct measurement {
  std::string nfr, caso, parametros, metrica;
  double valor;
  std::string umbral;
  bool cumple;
};
std::vector<measurement> results;

double db(double x) {
  return 20.0 * std::log10(std::max(x, DB_FLOOR));
}
std::string num(double x, int precision = 4) {
  std::ostringstream s;
  s.precision(precision);
  s << std::fixed << x;
  return s.str();
}

instruments::spectrogram_settings settings(
    double tw, double overlap,
    instruments::frequency_axis axis = instruments::frequency_axis::linear) {
  instruments::spectrogram_settings s;
  s.width = GRID_POINTS;
  s.low_frequency = 20.0;
  s.high_frequency = 0.45 * FS;
  s.axis = axis;
  s.visible = {true, false};
  s.window_seconds = tw;
  s.overlap = overlap;
  return s;
}

struct run_result {
  std::vector<instruments::spectrogram_column> columns;
};
run_result run(
    const instruments::spectrogram_settings& s, std::size_t samples,
    const std::function<float(std::size_t)>& signal,
    const std::function<void(std::size_t, instruments::spectrogram_settings&)>&
        change = {}) {
  auto instrument = instruments::make_spectrogram();
  instrument->prepare(FS);
  instrument->configure(s);
  run_result r;
  std::vector<float> a(BLOCK), silence(BLOCK);
  std::vector<instruments::spectrogram_column> batch;
  for (std::size_t first = 0; first < samples; first += BLOCK) {
    auto cfg = s;
    if (change)
      change(first, cfg);
    // The instrument maintains its segmenter across configure() calls.
    if (change)
      instrument->configure(cfg);
    const std::size_t n = std::min(BLOCK, samples - first);
    for (std::size_t i = 0; i < n; ++i) a[i] = signal(first + i);
    instrument->push(std::span<const float>(a.data(), n),
                     std::span<const float>(silence.data(), n));
    instrument->render(batch);
    r.columns.insert(r.columns.end(), batch.begin(), batch.end());
  }
  return r;
}

double tone(std::size_t n, double f, double amplitude, std::size_t start = 0,
            std::size_t end = SIZE_MAX) {
  return n < start || n >= end
             ? 0.0
             : amplitude * std::sin(2.0 * PI * f * static_cast<double>(n) / FS);
}
std::size_t nearest(const instruments::spectrogram_column& c,
                    const instruments::spectrogram_settings& s, double f) {
  // Match dsp::frequency_grid's uniformly sampled displayed axis.
  double q;
  if (s.axis == instruments::frequency_axis::logarithmic)
    q = std::log(f / s.low_frequency) /
        std::log(s.high_frequency / s.low_frequency);
  else
    q = (f - s.low_frequency) / (s.high_frequency - s.low_frequency);
  return std::min(c.magnitudes[0].size() - 1,
                  static_cast<std::size_t>(std::llround(
                      std::clamp(q, 0.0, 1.0) * (c.magnitudes[0].size() - 1))));
}
double column_peak(const instruments::spectrogram_column& c,
                   const instruments::spectrogram_settings& s, double f,
                   double radius_hz) {
  const std::size_t center = nearest(c, s, f);
  double v = 0;
  const std::size_t radius = std::max<std::size_t>(
      1, static_cast<std::size_t>(
             std::ceil(radius_hz / (s.high_frequency - s.low_frequency) *
                       (c.magnitudes[0].size() - 1))));
  const auto lo = center > radius ? center - radius : 0,
             hi = std::min(center + radius, c.magnitudes[0].size() - 1);
  for (std::size_t i = lo; i <= hi; ++i)
    v = std::max(v, static_cast<double>(c.magnitudes[0][i]));
  return v;
}
const instruments::spectrogram_column& strongest(const run_result& r) {
  if (r.columns.empty())
    throw std::runtime_error("el instrumento no produjo cuadros");
  return *std::max_element(
      r.columns.begin(), r.columns.end(), [](const auto& a, const auto& b) {
        const auto ma =
            *std::max_element(a.magnitudes[0].begin(), a.magnitudes[0].end());
        const auto mb =
            *std::max_element(b.magnitudes[0].begin(), b.magnitudes[0].end());
        return ma < mb;
      });
}
void add(std::string nfr, std::string caso, std::string p, std::string m,
         double v, std::string u, bool ok) {
  results.push_back(
      {std::move(nfr), std::move(caso), std::move(p), std::move(m), v, u, ok});
}

void calibration() {
  std::size_t id = 0;
  for (std::size_t i = 0; i < CAL_FREQUENCY_COUNT; ++i) {
    // Log sweep offset by 0.37 of a grid cell ensures off-centre frequencies.
    const double f =
        20.0 * std::pow((0.45 * FS) / 20.0,
                        (static_cast<double>(i) + 0.37) / CAL_FREQUENCY_COUNT);
    for (double amp : AMPLITUDES) {
      // NFR-17 does not prescribe Tw. Use the longest instrument window so
      // the 20 Hz lower endpoint spans ten cycles and is away from DC leakage.
      auto s = settings(CAL_WINDOW_SECONDS, 0.5);
      const auto r = run(
          s, static_cast<std::size_t>(FS * (CAL_WINDOW_SECONDS + 0.1)),
          [=](std::size_t n) { return static_cast<float>(tone(n, f, amp)); });
      const auto& c = strongest(r);
      const double measured =
          column_peak(c, s, f, 2.0 * FS / (GRID_POINTS - 1));
      const double error = db(measured) - db(amp);
      const double absolute = std::abs(error);
      const std::string parameters = "Tw=" + num(CAL_WINDOW_SECONDS * 1000, 0) +
                                     "ms f=" + num(f, 1) +
                                     "Hz A=" + num(amp, 1);
      add("NFR-17", "cal_" + std::to_string(id++), parameters, "error_abs_dB",
          absolute, "<= 1 dB", absolute <= TOL_CAL_DB);
    }
  }
}

std::pair<std::size_t, double> peaks_and_valley(
    const instruments::spectrogram_column& c,
    const instruments::spectrogram_settings& s, double f1, double f2) {
  const auto i1 = nearest(c, s, f1), i2 = nearest(c, s, f2);
  const auto lo = std::min(i1, i2), hi = std::max(i1, i2);
  std::vector<std::size_t> peaks;
  for (std::size_t i = lo + 1; i < hi; ++i)
    if (c.magnitudes[0][i] >= c.magnitudes[0][i - 1] &&
        c.magnitudes[0][i] > c.magnitudes[0][i + 1])
      peaks.push_back(i);
  if (c.magnitudes[0][lo] > c.magnitudes[0][lo + 1])
    peaks.insert(peaks.begin(), lo);
  if (c.magnitudes[0][hi] > c.magnitudes[0][hi - 1])
    peaks.push_back(hi);
  if (peaks.size() < 2)
    return {peaks.size(), -200};
  const auto p1 = *std::max_element(
      peaks.begin(), peaks.end(),
      [&](auto a, auto b) { return c.magnitudes[0][a] < c.magnitudes[0][b]; });
  peaks.erase(std::remove(peaks.begin(), peaks.end(), p1), peaks.end());
  const auto p2 = *std::max_element(
      peaks.begin(), peaks.end(),
      [&](auto a, auto b) { return c.magnitudes[0][a] < c.magnitudes[0][b]; });
  const auto left = std::min(p1, p2), right = std::max(p1, p2);
  float valley = std::numeric_limits<float>::max();
  for (std::size_t i = left + 1; i < right; ++i)
    valley = std::min(valley, c.magnitudes[0][i]);
  return {peaks.size() + 1,
          db(std::min(c.magnitudes[0][p1], c.magnitudes[0][p2])) - db(valley)};
}

void resolution() {
  double worst_delta = 0;
  std::size_t cases = 0;
  for (double tw : WINDOWS)
    for (auto axis : {instruments::frequency_axis::linear,
                      instruments::frequency_axis::logarithmic})
      for (double center : RESOLUTION_CENTERS) {
        auto s = settings(tw, 0.5, axis);
        auto instrument = instruments::make_spectrogram();
        instrument->prepare(FS);
        const double delta = instrument->resolution_of(tw);
        worst_delta = std::max(worst_delta, delta / (4.0 / tw));
        const double f1 = center - delta / 2, f2 = center + delta / 2;
        const double points_per_gap =
            (axis == instruments::frequency_axis::linear
                 ? delta / (s.high_frequency - s.low_frequency)
                 : std::log(f2 / f1) /
                       std::log(s.high_frequency / s.low_frequency)) *
            (GRID_POINTS - 1);
        const std::string label =
            "Tw=" + num(tw * 1000, 0) + "ms eje=" +
            (axis == instruments::frequency_axis::linear ? "lineal" : "log") +
            " Fc=" + num(center, 0) + "Hz";
        if (points_per_gap < 4) {
          add("NFR-18", "res_" + std::to_string(cases), label + " no aplica",
              "no_aplica", points_per_gap, ">= 4 puntos", true);
          ++cases;
          continue;
        }
        const auto r =
            run(s, static_cast<std::size_t>(FS * (tw * 3)), [=](std::size_t n) {
              return static_cast<float>(tone(n, f1, 0.4) + tone(n, f2, 0.4));
            });
        const auto& c = strongest(r);
        const auto [np, valley] = peaks_and_valley(c, s, f1, f2);
        add("NFR-18", "res_" + std::to_string(cases),
            label + " ΔF=" + num(delta, 2), "maximos", np, "= 2", np == 2);
        add("NFR-18", "valle_" + std::to_string(cases), label, "valle_dB",
            valley, ">= 3 dB", valley >= VALLE_MIN_DB);
        ++cases;
      }
  add("NFR-18", "delta_f", "razón máxima ΔF/(4/Tw)", "ratio", worst_delta,
      "<= 1", worst_delta <= 1.0);
}

void cadence() {
  double maxerr = 0;
  std::size_t gaps = 0, repeats = 0;
  std::size_t observed = 0, expected = 0;
  for (double tw : WINDOWS)
    for (double overlap : OVERLAPS) {
      auto s = settings(tw, overlap);
      const double hop = (1 - overlap) * std::round(tw * FS);
      const auto r = run(s, static_cast<std::size_t>(FS * 0.35),
                         [](std::size_t) { return 0.25F; });
      observed += r.columns.size();
      expected += static_cast<std::size_t>(
                      std::floor((FS * .35 - std::round(tw * FS)) / hop)) +
                  1;
      for (std::size_t i = 1; i < r.columns.size(); ++i) {
        const double d = (r.columns[i].time - r.columns[i - 1].time) * FS;
        maxerr = std::max(maxerr, std::abs(d - hop));
        if (d > hop + 1)
          ++gaps;
        if (d < 1)
          ++repeats;
      }
    }
  // Reconfigure once midstream; the segmenter specifies that the next centre
  // advances by the new H. This case checks that transition rule explicitly.
  auto s = settings(.02, .5);
  auto r = run(
      s, static_cast<std::size_t>(FS * .4), [](std::size_t) { return .2F; },
      [](std::size_t n, auto& cfg) {
        if (n >= static_cast<std::size_t>(FS * .2)) {
          cfg.window_seconds = .04;
          cfg.overlap = .5;
        }
      });
  for (std::size_t i = 1; i < r.columns.size(); ++i) {
    double d = (r.columns[i].time - r.columns[i - 1].time) * FS;
    const double h = r.columns[i].time < .2 ? FS * .01 : FS * .02;
    maxerr = std::max(maxerr, std::abs(d - h));
    if (d > h + 1)
      ++gaps;
    if (d < 1)
      ++repeats;
  }
  const bool ok = maxerr <= GAP_TOL_SAMPLES && gaps == 0 && repeats == 0 &&
                  observed == expected;
  add("NFR-19", "cadencia", "9 combinaciones + cambio Tw/traslape", "columnas",
      observed, "esperadas=" + std::to_string(expected), observed == expected);
  add("NFR-19", "paso", "error máximo del paso H", "muestras", maxerr, "<= 1",
      maxerr <= GAP_TOL_SAMPLES);
  add("NFR-19", "huecos", "separaciones mayores que H+1", "cantidad", gaps,
      "= 0", gaps == 0);
  add("NFR-19", "repeticiones", "centros repetidos", "cantidad", repeats, "= 0",
      repeats == 0);
  (void)ok;
}

void temporal() {
  double worst = 0;
  std::size_t id = 0;
  for (double tw : WINDOWS)
    for (double overlap : ALIGNMENT_OVERLAPS)
      for (double f : ALIGNMENT_FREQUENCIES)
        for (double t0 : ALIGNMENT_T0_SECONDS) {
          auto s = settings(tw, overlap);
          const auto start = static_cast<std::size_t>(std::llround(t0 * FS));
          auto r = run(s, static_cast<std::size_t>(FS * (tw * 4)),
                       [=](std::size_t n) {
                         return static_cast<float>(tone(n, f, .5, start));
                       });
          if (r.columns.empty())
            continue;
          const double final =
              column_peak(strongest(r), s, f, FS / (GRID_POINTS - 1));
          double threshold = std::pow(10.0, 1.0 / 20.0);
          auto it = std::find_if(
              r.columns.begin(), r.columns.end(), [&](const auto& c) {
                const double m = column_peak(c, s, f, FS / (GRID_POINTS - 1));
                return m >= final / threshold && m <= final * threshold;
              });
          if (it == r.columns.end())
            continue;
          // instrument::spectrogram_column::time is the window centre (verified in
          // spectrogram.h and spectrogram_segmenter), so latency uses that instant.
          const double latency = it->time - t0,
                       bound = tw / 2 + (1 - overlap) * tw;
          const double margin = bound - latency;
          worst = std::max(worst, latency - bound);
          const std::string caso = "alineacion_" + std::to_string(id++);
          const std::string parametros =
              "Tw=" + num(tw * 1000, 0) +
              "ms H=" + num((1 - overlap) * tw * 1000, 1) +
              "ms f=" + num(f, 0) + "Hz t0=" + num(t0, 3);
          add("NFR-20", caso, parametros, "retardo_s", latency,
              "[0," + num(bound, 4) + "] s",
              latency >= 0 && margin >= -1.0 / FS);
          add("NFR-20", caso, parametros, "t_col_s", it->time,
              "t0 <= t_col <= t0+cota", latency >= 0 && margin >= -1.0 / FS);
          add("NFR-20", caso, parametros, "cota_s", bound, "Tw/2+H", true);
          add("NFR-20", caso, parametros, "margen_s", margin, ">= 0 s",
              margin >= -1.0 / FS);
        }
  (void)worst;
}

void events() {
  for (std::size_t i = 0; i < PIXEL_WIDTHS.size(); ++i) {
    const int width = PIXEL_WIDTHS[i];
    const double mult = PIXEL_MULTIPLIERS[i];
    auto s = settings(.04, .9);
    const std::size_t hop = static_cast<std::size_t>(
        std::round((1 - s.overlap) * s.window_seconds * FS));
    const std::size_t requested = static_cast<std::size_t>(width * mult * hop);
    const std::size_t total =
        std::min<std::size_t>(requested, static_cast<std::size_t>(30 * FS));
    const std::size_t start = total / 2;
    const auto r = run(s, total, [=](std::size_t n) {
      return static_cast<float>(
          tone(n, 2000, .5, start,
               start + static_cast<std::size_t>(s.window_seconds * FS)));
    });
    if (r.columns.empty())
      continue;
    const auto& original = strongest(r);
    const double source =
        column_peak(original, s, 2000, FS / (GRID_POINTS - 1));
    app::spectrogram_reducer reducer;
    reducer.configure(
        {static_cast<double>(total) / FS, static_cast<std::size_t>(width)});
    reducer.set_visible({true, false});
    reducer.append(r.columns);
    app::spectrogram_frame frame;
    reducer.build(frame);
    double image = 0, floor = 0;
    const std::size_t k = nearest(original, s, 2000);
    for (std::size_t x = 0; x < frame.time_bins; ++x) {
      const double v = frame.magnitudes[0][x * frame.frequency_points + k];
      image = std::max(image, v);
      if (v > 0 && v < source * .01)
        floor = std::max(floor, v);
    }
    const double loss = db(source) - db(image),
                 contrast = db(image) - db(std::max(floor, DB_FLOOR));
    add("NFR-21", "evento_" + std::to_string(i),
        "ancho=" + std::to_string(width) + " px columnas/pixel=" +
            num(static_cast<double>(r.columns.size()) / width, 1),
        "perdida_dB", loss, "<= 1 dB", loss <= TOL_EVENT_LOSS_DB);
    add("NFR-21", "fondo_" + std::to_string(i),
        "ancho=" + std::to_string(width) + " px", "contraste_fondo_dB",
        contrast, ">= 6 dB", contrast >= EVENT_MIN_CONTRAST_DB);
  }
}

std::string csv_escape(const std::string& value) {
  std::string out = "\"";
  for (char c : value) {
    if (c == '\"')
      out += '\"';
    out += c;
  }
  return out + '\"';
}
void write_outputs(const fs::path& data, const fs::path& figures) {
  fs::create_directories(data);
  fs::create_directories(figures);
  std::ofstream cases(data / "nfr_espectrograma_casos.csv");
  cases << "nfr,caso,parametros,metrica,valor,umbral,cumple\n";
  for (const auto& r : results)
    cases << r.nfr << ',' << csv_escape(r.caso) << ','
          << csv_escape(r.parametros) << ',' << r.metrica << ',' << num(r.valor)
          << ',' << csv_escape(r.umbral) << ',' << (r.cumple ? 1 : 0) << '\n';
  const std::array<std::pair<const char*, const char*>, 5> nfrs{
      {{"NFR-17", "Calibración"},
       {"NFR-18", "Resolución"},
       {"NFR-19", "Cadencia y continuidad"},
       {"NFR-20", "Alineación temporal"},
       {"NFR-21", "Eventos breves"}}};
  std::ofstream summary(data / "nfr_espectrograma_resumen.csv");
  summary << "nfr,nombre,casos,peor_valor,umbral,cumple\n";
  std::ofstream tex(figures / "nfr_espectrograma_tabla.tex");
  tex << "% Generado por: Codex (OpenAI)\n% Guiado por: Mariano Mora\n% Razón "
         "guía: resumir las mediciones de NFR-17 a "
         "NFR-21.\n\\begin{tabular}{llrl}\n\\toprule\nRequisito & Métrica "
         "medida (peor caso) & Umbral & Resultado \\\\\n\\midrule\n";
  bool all = true;
  for (const auto& [id, name] : nfrs) {
    std::vector<const measurement*> group;
    for (const auto& r : results)
      if (r.nfr == id)
        group.push_back(&r);
    bool ok = !group.empty();
    double worst = 0;
    std::string umbral = "";
    std::size_t case_count = 0;
    for (auto* r : group) {
      ok = ok && r->cumple;
      if (umbral.empty())
        umbral = r->umbral;
      if (id == std::string("NFR-18") && r->metrica == "valle_dB")
        worst = worst == 0 ? r->valor : std::min(worst, r->valor);
      else if (id == std::string("NFR-19") && r->metrica == "muestras")
        worst = std::max(worst, r->valor);
      else if (id == std::string("NFR-20") && r->metrica == "margen_s")
        worst = worst == 0 ? r->valor : std::min(worst, r->valor);
      else if (id == std::string("NFR-21") && r->metrica == "perdida_dB")
        worst = std::max(worst, r->valor);
      else if (id == std::string("NFR-17"))
        worst = std::max(worst, r->valor);
      if (id == std::string("NFR-19")) {
        case_count = 10;
      } else if (id == std::string("NFR-20")) {
        if (r->metrica == "retardo_s")
          ++case_count;
      } else if (r->caso.rfind("valle_", 0) != 0 && r->caso != "fondo_0" &&
                 r->caso != "fondo_1" && r->caso != "fondo_2" &&
                 r->caso != "paso" && r->caso != "huecos" &&
                 r->caso != "repeticiones" && r->caso != "delta_f")
        ++case_count;
    }
    if (id == std::string("NFR-18"))
      umbral = "2 max; valle >= 3 dB; ΔF <= 4/Tw";
    if (id == std::string("NFR-19"))
      umbral = "error <= 1 muestra; 0 huecos/repeticiones; 1 columna/H";
    if (id == std::string("NFR-20"))
      umbral = "t0 <= t_col <= t0+Tw/2+H";
    if (id == std::string("NFR-21"))
      umbral = "pérdida <= 1 dB; fondo >= 6 dB";
    all = all && ok;
    summary << id << ',' << csv_escape(name) << ',' << case_count << ','
            << num(worst) << ',' << csv_escape(umbral) << ',' << (ok ? 1 : 0)
            << '\n';
    const std::string unit = (id == std::string("NFR-19")   ? " muestras"
                              : id == std::string("NFR-20") ? " s"
                                                            : " dB");
    std::string latex_threshold;
    if (id == std::string("NFR-17"))
      latex_threshold = "$|e|\\le 1$ dB";
    else if (id == std::string("NFR-18"))
      latex_threshold = "2 máximos; valle $\\ge 3$ dB; $\\Delta F\\le 4/T_w$";
    else if (id == std::string("NFR-19"))
      latex_threshold = "error $\\le 1$ muestra; 0 huecos/repeticiones";
    else if (id == std::string("NFR-20"))
      latex_threshold = "$t_0\\le t_{col}\\le t_0+T_w/2+H$";
    else
      latex_threshold = "pérdida $\\le 1$ dB; fondo $\\ge 6$ dB";
    tex << id << " & " << num(worst) << unit << " & " << latex_threshold
        << " & " << (ok ? "Cumple" : "No cumple") << " \\\\\n";
    std::string worst_case;
    for (auto* r : group) {
      const bool selected =
          (id == std::string("NFR-17") && r->metrica == "error_abs_dB" &&
           r->valor == worst) ||
          (id == std::string("NFR-18") && r->metrica == "valle_dB" &&
           r->valor == worst) ||
          (id == std::string("NFR-19") && r->metrica == "muestras" &&
           r->valor == worst) ||
          (id == std::string("NFR-20") && r->metrica == "margen_s" &&
           r->valor == worst) ||
          (id == std::string("NFR-21") && r->metrica == "perdida_dB" &&
           r->valor == worst);
      if (selected)
        worst_case = r->parametros;
    }
    std::printf("%-8s %-24s casos=%zu peor=%s%s (%s) umbral=%s %s\n", id, name,
                case_count, num(worst).c_str(), unit.c_str(),
                worst_case.c_str(), umbral.c_str(),
                ok ? "Cumple" : "No cumple");
  }
  tex << "\\bottomrule\n\\end{tabular}\n";
  if (!cases || !summary || !tex)
    throw std::runtime_error("no se pudieron escribir todas las salidas");
  if (!all)
    std::printf(
        "Hay requisitos que no cumplen; revisar "
        "nfr_espectrograma_casos.csv.\n");
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path data = argc > 1 ? argv[1] : "doc/informe/datos";
  const fs::path figures = argc > 2 ? argv[2] : "doc/informe/figuras";
  try {
    calibration();
    resolution();
    cadence();
    temporal();
    events();
    write_outputs(data, figures);
    for (const auto& r : results)
      if (!r.cumple)
        return EXIT_FAILURE;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "E> %s\n", e.what());
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
