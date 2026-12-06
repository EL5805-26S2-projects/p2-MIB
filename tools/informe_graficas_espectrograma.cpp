/* Genera cuadros CSV del espectrograma estéreo con el ecualizador activo.
 *
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: producir una figura del informe con cuadros del instrumento,
 * mostrando los dos canales, T_w y el traslape para un barrido de frecuencia.
 */

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <vector>

#include "dsp/equalizer.h"
#include "instruments/factory.h"
#include "report/csv_writer.h"

namespace {

namespace fs = std::filesystem;
constexpr double SAMPLE_RATE = 48000.0;
constexpr double SWEEP_SECONDS = 3.0;
constexpr double WARMUP_SECONDS = 0.02;
constexpr double START_HZ = 80.0;
constexpr double END_HZ = 8000.0;
constexpr double WINDOW_SECONDS = 0.04;
constexpr double OVERLAP = 0.75;
constexpr std::size_t N_FREQ_IN = 512;
constexpr std::size_t N_FREQ_OUT = 64;
constexpr std::size_t FRAME_STEP_OUT_MS = 50;
constexpr std::size_t FRAME_HOP_MS = static_cast<std::size_t>(
    (1.0 - OVERLAP) * WINDOW_SECONDS * 1000.0 + 0.5);
constexpr std::size_t FRAME_STEP_OUT =
    (FRAME_STEP_OUT_MS + FRAME_HOP_MS / 2) / FRAME_HOP_MS;
constexpr double DISPLAY_MIN_DBFS = -80.0;
constexpr double DISPLAY_MAX_DBFS = 0.0;
constexpr std::size_t BLOCK = 256;
constexpr std::array<float, dsp::EQ_NUM_BANDS> GAINS_DB{
    0.0F, 0.0F, 6.0F, -6.0F, 0.0F, 6.0F, -6.0F, 0.0F, 6.0F, -6.0F};

float chirp_sample(double time, bool descending) {
  const double ratio = END_HZ / START_HZ;
  const double logarithm = std::log(ratio);
  const double phase = descending
      ? 2.0 * std::acos(-1.0) * END_HZ * SWEEP_SECONDS / logarithm *
            (1.0 - std::pow(ratio, -time / SWEEP_SECONDS))
      : 2.0 * std::acos(-1.0) * START_HZ * SWEEP_SECONDS / logarithm *
            (std::pow(ratio, time / SWEEP_SECONDS) - 1.0);
  return static_cast<float>(0.45 * std::sin(phase));
}

void save(const fs::path& path, const report::csv_table& table) {
  if (!report::write_csv(path, table)) {
    throw std::runtime_error("no se pudo escribir " + path.string());
  }
  std::printf("  %s (%zu filas)\n", path.string().c_str(), table.rows.size());
}

std::array<double, N_FREQ_OUT> output_frequencies(double low, double high) {
  std::array<double, N_FREQ_OUT> frequencies{};
  const double ratio = high / low;
  for (std::size_t i = 0; i < N_FREQ_OUT; ++i) {
    frequencies[i] = low * std::pow(ratio, static_cast<double>(i) /
                                               static_cast<double>(N_FREQ_OUT - 1));
  }
  return frequencies;
}

std::array<double, N_FREQ_OUT + 1> output_edges(
    const std::array<double, N_FREQ_OUT>& frequencies, double low, double high) {
  std::array<double, N_FREQ_OUT + 1> edges{};
  edges.front() = low;
  edges.back() = high;
  for (std::size_t i = 1; i < N_FREQ_OUT; ++i) {
    edges[i] = std::sqrt(frequencies[i - 1] * frequencies[i]);
  }
  return edges;
}

std::array<double, N_FREQ_OUT> reduce_power(
    const std::vector<float>& magnitudes,
    const std::array<double, N_FREQ_OUT + 1>& edges,
    double low, double high) {
  std::array<double, N_FREQ_OUT> power_sums{};
  std::array<std::size_t, N_FREQ_OUT> counts{};
  const double source_step = (high - low) / static_cast<double>(N_FREQ_IN - 1);
  for (std::size_t source = 0; source < magnitudes.size(); ++source) {
    const double frequency = low + source_step * static_cast<double>(source);
    if (frequency < low || frequency > high) {
      continue;
    }
    const auto upper = std::upper_bound(edges.begin(), edges.end(), frequency);
    const std::size_t bin = std::min(
        N_FREQ_OUT - 1,
        static_cast<std::size_t>(std::distance(edges.begin(), upper) - 1));
    const double magnitude = static_cast<double>(magnitudes[source]);
    power_sums[bin] += magnitude * magnitude;
    ++counts[bin];
  }

  for (std::size_t bin = 0; bin < N_FREQ_OUT; ++bin) {
    if (counts[bin] != 0) {
      power_sums[bin] /= static_cast<double>(counts[bin]);
    } else {
      // At the low end, source bins are farther apart than display bins.
      // Retain the nearest measured value instead of creating visual holes.
      const double center = std::sqrt(edges[bin] * edges[bin + 1]);
      const auto source = static_cast<std::size_t>(std::clamp(
          std::llround((center - low) / source_step), 0LL,
          static_cast<long long>(N_FREQ_IN - 1)));
      const double magnitude = static_cast<double>(magnitudes[source]);
      power_sums[bin] = magnitude * magnitude;
    }
  }
  return power_sums;
}

double power_to_dbfs(double power) {
  const double magnitude = std::sqrt(std::max(power, 0.0));
  const double dbfs = 20.0 * std::log10(std::max(magnitude, 1.0e-6));
  return std::clamp(dbfs, DISPLAY_MIN_DBFS, DISPLAY_MAX_DBFS);
}

void generate(const fs::path& dir) {
  constexpr std::size_t warmup =
      static_cast<std::size_t>(WARMUP_SECONDS * SAMPLE_RATE);
  constexpr std::size_t sweep_frames =
      static_cast<std::size_t>(SWEEP_SECONDS * SAMPLE_RATE);
  constexpr std::size_t total_frames = warmup + sweep_frames;

  dsp::equalizer<float> eq_a;
  dsp::equalizer<float> eq_b;
  eq_a.prepare(static_cast<std::size_t>(SAMPLE_RATE), BLOCK);
  eq_b.prepare(static_cast<std::size_t>(SAMPLE_RATE), BLOCK);
  for (std::size_t band = 0; band < GAINS_DB.size(); ++band) {
    eq_a.set_band_gain_db(band, GAINS_DB[band]);
    eq_b.set_band_gain_db(band, GAINS_DB[band]);
  }
  eq_a.set_enabled(true);
  eq_b.set_enabled(true);

  auto instrument = instruments::make_spectrogram();
  instrument->prepare(SAMPLE_RATE);
  instruments::spectrogram_settings settings;
  settings.width = N_FREQ_IN;
  settings.low_frequency = 40.0;
  settings.high_frequency = END_HZ;
  settings.visible = {true, true};
  settings.window_seconds = WINDOW_SECONDS;
  settings.overlap = OVERLAP;
  instrument->configure(settings);

  std::vector<float> input_a(BLOCK), input_b(BLOCK), output_a(BLOCK), output_b(BLOCK);
  std::vector<instruments::spectrogram_column> columns;
  report::csv_table table{
      .header = {"tiempo_s", "frecuencia_hz", "canal_a_dbfs", "canal_b_dbfs"},
      .rows = {}};
  table.rows.reserve((sweep_frames / (BLOCK * 3 / 4) / FRAME_STEP_OUT) * N_FREQ_OUT);
  const auto frequencies = output_frequencies(settings.low_frequency,
                                              settings.high_frequency);
  const auto edges = output_edges(frequencies, settings.low_frequency,
                                  settings.high_frequency);
  std::size_t frame_index = 0;

  for (std::size_t first = 0; first < total_frames; first += BLOCK) {
    const std::size_t count = std::min(BLOCK, total_frames - first);
    for (std::size_t i = 0; i < count; ++i) {
      const std::size_t sample = first + i;
      if (sample < warmup) {
        input_a[i] = 0.0F;
        input_b[i] = 0.0F;
      } else {
        const double t = static_cast<double>(sample - warmup) / SAMPLE_RATE;
        input_a[i] = chirp_sample(t, false);
        input_b[i] = chirp_sample(t, true);
      }
    }
    const auto in_a = std::span<const float>(input_a.data(), count);
    const auto in_b = std::span<const float>(input_b.data(), count);
    const auto out_a = std::span<float>(output_a.data(), count);
    const auto out_b = std::span<float>(output_b.data(), count);
    eq_a.process(in_a, out_a);
    eq_b.process(in_b, out_b);
    instrument->push(out_a, out_b);
    instrument->render(columns);

    for (const auto& column : columns) {
      const double time = column.time - WARMUP_SECONDS;
      if (time < 0.0) {
        continue;
      }
      const std::size_t current_frame = frame_index++;
      if (current_frame % FRAME_STEP_OUT != 0 ||
          column.magnitudes[0].size() != N_FREQ_IN ||
          column.magnitudes[1].size() != N_FREQ_IN) {
        continue;
      }
      const auto power_a = reduce_power(column.magnitudes[0], edges,
                                        settings.low_frequency,
                                        settings.high_frequency);
      const auto power_b = reduce_power(column.magnitudes[1], edges,
                                        settings.low_frequency,
                                        settings.high_frequency);
      for (std::size_t k = 0; k < N_FREQ_OUT; ++k) {
        table.rows.push_back({time, frequencies[k], power_to_dbfs(power_a[k]),
                              power_to_dbfs(power_b[k])});
      }
    }
  }
  if (table.rows.empty()) {
    throw std::runtime_error("el instrumento no produjo cuadros");
  }
  save(dir / "espectrograma_barrido.csv", table);
  std::printf("Espectrograma: %zu cuadros por canal, %zu bins de salida, T_w = %.0f ms, traslape = %.0f%%\n",
              table.rows.size() / N_FREQ_OUT, N_FREQ_OUT, WINDOW_SECONDS * 1000.0,
              OVERLAP * 100.0);
}

}  // namespace

int main(int argc, char* argv[]) {
  const fs::path dir = argc > 1 ? fs::path(argv[1]) : "doc/informe/datos";
  try {
    fs::create_directories(dir);
    generate(dir);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "E> %s\n", e.what());
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
