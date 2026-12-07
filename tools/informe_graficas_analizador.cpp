/* Genera los datos de las gráficas 1 a 3 del informe en CSV, con cuadros
 * del analizador de espectro del grupo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54 y #55 (sección 4.1 del enunciado). Las gráficas deben
 * construirse con cuadros de nuestros instrumentos; los fragmentos de
 * doc/informe/figuras/ dibujan estos CSV con pgfplots.
 *
 * Uso: informe_graficas_analizador [directorio]
 *      (por omisión doc/informe/datos)
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "report/csv_writer.h"
#include "report/spectrum_analyzer_figures.h"

namespace {

namespace fs = std::filesystem;

constexpr double SAMPLE_RATE = 48000.0;
constexpr std::size_t WIDTH = 1000;

/// Graph 1: three linear views, one of them 20 Hz wide (sección 4.1).
constexpr std::array<std::array<double, 2>, 3> TONE_PAIR_VIEWS{{
    {990.0, 1010.0},
    {1000.0, 3000.0},
    {0.0, SAMPLE_RATE / 2.0},
}};

/// Graph 2: fixed view of 1-3 kHz, from the point next to 2 kHz, over five
/// intervals of the axis (six consecutive points), 20 tones per interval.
constexpr std::size_t SWEEP_FIRST_POINT = 499;
constexpr std::size_t SWEEP_INTERVALS = 5;
constexpr std::size_t SWEEP_STEPS = 20;

/// Graph 3: alternating boosts and cuts, as tests/test_equalizer_design.cpp.
constexpr std::array<float, dsp::EQ_NUM_BANDS> NON_FLAT{
    6.0F, -6.0F, 12.0F, -12.0F, 6.0F, -6.0F, 12.0F, -12.0F, 6.0F, -6.0F};
constexpr double RESPONSE_SECONDS = 5.0;  // NFR-14
constexpr unsigned NOISE_SEED = 21;
constexpr double RESPONSE_LOW_HZ = 20.0;

report::figure_view view(
    double low, double high,
    instruments::frequency_axis axis = instruments::frequency_axis::linear) {
  return {.sample_rate = SAMPLE_RATE,
          .width = WIDTH,
          .low_frequency = low,
          .high_frequency = high,
          .axis = axis};
}

void save(const fs::path& path, const report::csv_table& table) {
  if (!report::write_csv(path, table)) {
    throw std::runtime_error("cannot write " + path.string());
  }
  std::printf("  %s (%zu filas)\n", path.string().c_str(), table.rows.size());
}

void tone_pairs(const fs::path& dir) {
  report::csv_table summary{
      .header = {"vista", "ancho_hz", "delta_fr_hz", "f1_hz", "f2_hz",
                 "caida_db", "zoom_min_hz", "zoom_max_hz", "vista_min_hz",
                 "vista_max_hz"},
      .rows = {}};
  for (std::size_t i = 0; i < TONE_PAIR_VIEWS.size(); ++i) {
    const auto& [low, high] = TONE_PAIR_VIEWS[i];
    const auto figure = report::tone_pair(view(low, high));
    report::csv_table frame{.header = {"f_hz", "magnitud_db"}, .rows = {}};
    for (const report::spectrum_row& r : figure.rows) {
      frame.rows.push_back({r.frequency, r.magnitude_db});
    }
    save(dir / ("analizador_resolucion_vista" + std::to_string(i + 1) + ".csv"),
         frame);
    summary.rows.push_back({static_cast<double>(i + 1), high - low,
                            figure.resolution_hz, figure.first_hz,
                            figure.second_hz, figure.dip_db, figure.zoom_low,
                            figure.zoom_high, low, high});
    std::printf("Gráfica 1, vista %zu: ΔFr = %.4f Hz, caída %.2f dB\n", i + 1,
                figure.resolution_hz, figure.dip_db);
  }
  save(dir / "analizador_resolucion_tonos.csv", summary);
}

void amplitude_sweep(const fs::path& dir) {
  const auto figure = report::amplitude_sweep(
      view(1000.0, 3000.0), SWEEP_FIRST_POINT, SWEEP_INTERVALS, SWEEP_STEPS);
  report::csv_table errors{.header = {"f_hz", "error_db"}, .rows = {}};
  double worst = 0.0;
  for (const report::amplitude_row& r : figure.rows) {
    errors.rows.push_back({r.frequency, r.error_db});
    worst = std::max(worst, std::abs(r.error_db));
  }
  report::csv_table points{.header = {"f_hz"}, .rows = {}};
  for (const double f : figure.axis_points) {
    points.rows.push_back({f});
  }
  save(dir / "analizador_amplitud_error.csv", errors);
  save(dir / "analizador_amplitud_puntos.csv", points);
  std::printf("Gráfica 2: peor |error| %.3f dB en %zu tonos\n", worst,
              figure.rows.size());
}

void equalizer_response(const fs::path& dir) {
  const auto rows =
      report::equalizer_response(view(RESPONSE_LOW_HZ, SAMPLE_RATE / 2.0,
                                      instruments::frequency_axis::logarithmic),
                                 NON_FLAT, RESPONSE_SECONDS, NOISE_SEED);
  report::csv_table table{
      .header = {"f_hz", "med_db", "med_grados", "teo_db", "teo_grados"},
      .rows = {}};
  for (const report::response_row& r : rows) {
    table.rows.push_back({r.frequency, r.measured_db, r.measured_degrees,
                          r.theory_db, r.theory_degrees});
  }
  save(dir / "analizador_respuesta_h.csv", table);
}

}  // namespace

int main(int argc, char* argv[]) {
  const fs::path dir = argc > 1 ? fs::path(argv[1]) : "doc/informe/datos";
  try {
    fs::create_directories(dir);
    tone_pairs(dir);
    amplitude_sweep(dir);
    equalizer_response(dir);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "E> %s\n", e.what());
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
