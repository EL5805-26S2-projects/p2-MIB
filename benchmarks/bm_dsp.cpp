/**
 * @file bm_dsp.cpp
 * @brief Benchmark suite of the DSP stages (Google Benchmark).
 * @version v0.1.1
 *
 * Copyright (C) 2023-2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

/* Modificación: costo por cuadro del osciloscopio.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: NFR-22 pide medir en bm_dsp el costo por cuadro de cada
 * instrumento; el osciloscopio se mide con traza interpolada y con mínimo
 * y máximo por pixel, sin disparo y con disparo (M1-09).
 */

/* Modificación: costo por cuadro del analizador de espectro.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: NFR-22 pide medir en bm_dsp el costo por cuadro de cada
 * instrumento; el analizador se mide como el osciloscopio, con ambos
 * espectros en cuatro vistas del estudio de M2-01 (#29, decisión 5).
 */

/* Modificación: costo por columna del espectrograma.
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: NFR-22 exige medir el costo de producir un cuadro del
 * espectrograma en bm_dsp; cada iteración entrega un avance H.
 */

#include <benchmark/benchmark.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include "dsp/volume.h"
#include "instruments/factory.h"

// DESIGN LORE: The reference volume stage is benchmarked so the harness
// has a working example of the pattern (prepare once, process in the
// timed loop, defeat the optimizer) to copy for new stages.

/// Sampling rate used to prepare the stages, in Hz.
static constexpr std::size_t BM_SAMPLE_RATE = 48000;

/// Constant input sample for the float benchmarks.
static constexpr float BM_INPUT = 0.5f;

/// Gain applied by the volume benchmark, in dB.
static constexpr float BM_GAIN_DB = -6.0f;

static void BM_Volume_Float(benchmark::State& state) {
  const auto block = static_cast<std::size_t>(state.range(0));
  dsp::volume<float> dut;
  dut.prepare(BM_SAMPLE_RATE, block);
  dut.set_gain_db(BM_GAIN_DB);
  std::vector<float> in(block, BM_INPUT);
  std::vector<float> out(block, 0.0f);

  for (auto _ : state) {
    dut.process(in, out);
    benchmark::DoNotOptimize(out.data());
    benchmark::ClobberMemory();
  }
  state.SetItemsProcessed(state.iterations() *
                          static_cast<std::int64_t>(block));
}
BENCHMARK(BM_Volume_Float)->RangeMultiplier(2)->Range(64, 4096);

// ---------------------------------------------------------------------------
// Oscilloscope: cost per frame (NFR-22)
// ---------------------------------------------------------------------------

/// Signal time delivered before each frame: 50 ms, the longest period
/// between frames allowed by NFR-16.
static constexpr double BM_SCOPE_BLOCK_SECONDS = 0.05;
/// Frequency of the test sine, in Hz.
static constexpr double BM_SCOPE_FREQUENCY = 1000.0;
/// Width of the screen, P.
static constexpr std::size_t BM_SCOPE_WIDTH = 1000;

/**
 * @brief Cost of one oscilloscope frame: 50 ms of two channels pushed,
 *        then render().
 *
 * @details
 * state.range(0) is the horizontal scale in microseconds per division:
 *  - 100 us/div:   480 samples on screen, fewer than P -> interpolated;
 *  - 10 ms/div:  4800 samples -> min/max per pixel;
 *  - 1 s/div:  480000 samples (10 s) -> min/max over the whole history.
 * state.range(1) is 0 for the trigger off and 1 for normal mode on a
 * 1 kHz sine (detection, crossing refinement and frame).
 * The history is filled with 10.5 s first, so every frame is complete.
 * One item is one frame; the time per item is the cost per frame.
 */
static void BM_Oscilloscope_Frame(benchmark::State& state) {
  const double fs = static_cast<double>(BM_SAMPLE_RATE);
  const auto block = static_cast<std::size_t>(BM_SCOPE_BLOCK_SECONDS * fs);
  auto scope = instruments::make_oscilloscope();
  scope->prepare(fs);
  instruments::scope_settings settings;
  settings.width = BM_SCOPE_WIDTH;
  settings.seconds_per_division = static_cast<double>(state.range(0)) * 1e-6;
  settings.trigger_mode = state.range(1) == 0
                              ? instruments::scope_trigger_mode::off
                              : instruments::scope_trigger_mode::normal;
  scope->configure(settings);

  std::vector<float> a(block);
  std::vector<float> b(block);
  std::int64_t n = 0;
  const auto fill = [&] {
    for (std::size_t i = 0; i < block; ++i, ++n) {
      const double x =
          0.5 * std::sin(2.0 * std::numbers::pi * BM_SCOPE_FREQUENCY * n / fs);
      a[i] = static_cast<float>(x);
      b[i] = static_cast<float>(0.5 * x);
    }
  };
  instruments::scope_frame frame;
  for (double t = 0.0; t < 10.5; t += BM_SCOPE_BLOCK_SECONDS) {
    fill();
    scope->push(a, b);
  }

  for (auto _ : state) {
    state.PauseTiming();
    fill();  // building the signal is not part of the cost
    state.ResumeTiming();
    scope->push(a, b);
    benchmark::DoNotOptimize(scope->render(frame));
    benchmark::ClobberMemory();
  }
  state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_Oscilloscope_Frame)
    ->ArgNames({"us_per_div", "triggered"})
    ->ArgsProduct({{100, 10000, 1000000}, {0, 1}})
    ->Unit(benchmark::kMicrosecond);

// ---------------------------------------------------------------------------
// Spectrum analyzer: cost per frame (NFR-22)
// ---------------------------------------------------------------------------

/// Signal time delivered before each frame: 50 ms, the longest hop.
static constexpr double BM_ANALYZER_BLOCK_SECONDS = 0.05;

/// @brief One view of the benchmark (scripts/analizador/escenarios.py).
struct bm_analyzer_view {
  const char* name;
  double sample_rate;
  std::size_t width;
  double low;
  double high;
  instruments::frequency_axis axis;
};

static constexpr bm_analyzer_view BM_ANALYZER_VIEWS[] = {
    {"lin 0-Fs/2 P=1000 48k", 48000.0, 1000, 0.0, 24000.0,
     instruments::frequency_axis::linear},
    {"lin 990-1010 Hz P=1000 48k", 48000.0, 1000, 990.0, 1010.0,
     instruments::frequency_axis::linear},
    {"log 10 Hz-Fs/2 P=1000 48k", 48000.0, 1000, 10.0, 24000.0,
     instruments::frequency_axis::logarithmic},
    {"log 10 Hz-Fs/2 P=2000 96k", 96000.0, 2000, 10.0, 48000.0,
     instruments::frequency_axis::logarithmic},
};

/**
 * @brief Cost of one analyzer frame with both spectra: 50 ms of two
 *        channels pushed, then render().
 *
 * @details
 * state.range(0) selects the view in BM_ANALYZER_VIEWS: linear over the
 * whole band (FFT only), linear 20 Hz wide (chirp-z only), and
 * logarithmic over the whole band at 48 and 96 kHz (both; the last one is
 * the worst case of the study).  The history is filled with 2 s first, so
 * every frame has a full window; 50 ms is at least one hop in every view,
 * so every render() computes a frame.  One item is one frame.
 */
static void BM_SpectrumAnalyzer_Frame(benchmark::State& state) {
  const bm_analyzer_view& v =
      BM_ANALYZER_VIEWS[static_cast<std::size_t>(state.range(0))];
  const auto block =
      static_cast<std::size_t>(BM_ANALYZER_BLOCK_SECONDS * v.sample_rate);
  auto analyzer = instruments::make_spectrum_analyzer();
  analyzer->prepare(v.sample_rate);
  instruments::spectrum_settings settings;
  settings.width = v.width;
  settings.low_frequency = v.low;
  settings.high_frequency = v.high;
  settings.axis = v.axis;
  settings.quantity = instruments::spectrum_quantity::both;
  analyzer->configure(settings);

  std::vector<float> a(block);
  std::vector<float> b(block);
  std::int64_t n = 0;
  const auto fill = [&] {
    for (std::size_t i = 0; i < block; ++i, ++n) {
      const double t = static_cast<double>(n) / v.sample_rate;
      a[i] = static_cast<float>(0.5 *
                                std::cos(2.0 * std::numbers::pi * 1000.0 * t));
      b[i] = static_cast<float>(0.25 *
                                std::cos(2.0 * std::numbers::pi * 3000.0 * t));
    }
  };
  instruments::spectrum_frame frame;
  for (double t = 0.0; t < 2.0; t += BM_ANALYZER_BLOCK_SECONDS) {
    fill();
    analyzer->push(a, b);
  }
  analyzer->render(frame);

  for (auto _ : state) {
    state.PauseTiming();
    fill();  // building the signal is not part of the cost
    state.ResumeTiming();
    analyzer->push(a, b);
    benchmark::DoNotOptimize(analyzer->render(frame));
    benchmark::ClobberMemory();
  }
  state.SetLabel(v.name);
  state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_SpectrumAnalyzer_Frame)
    ->ArgName("view")
    ->DenseRange(0, 3)
    ->Unit(benchmark::kMicrosecond);

// ---------------------------------------------------------------------------
// Spectrogram: cost per column (NFR-22)
// ---------------------------------------------------------------------------

static void BM_Spectrogram_Column(benchmark::State& state) {
  constexpr double fs = 48000.0;
  constexpr double window_seconds = 0.04;
  constexpr double overlap = 0.75;
  constexpr double frequency_a = 1000.0;
  constexpr double frequency_b = 3000.0;
  const std::size_t width = static_cast<std::size_t>(state.range(0));
  const std::size_t block = static_cast<std::size_t>(
      std::lround((1.0 - overlap) * window_seconds * fs));
  auto spectrogram = instruments::make_spectrogram();
  spectrogram->prepare(fs);
  instruments::spectrogram_settings settings;
  settings.width = width;
  settings.low_frequency = 0.0;
  settings.high_frequency = fs / 2.0;
  settings.visible = {true, true};
  settings.window_seconds = window_seconds;
  settings.overlap = overlap;
  spectrogram->configure(settings);

  std::vector<float> a(block);
  std::vector<float> b(block);
  std::vector<instruments::spectrogram_column> columns;
  std::int64_t n = 0;
  const auto fill = [&] {
    for (std::size_t i = 0; i < block; ++i, ++n) {
      const double time = static_cast<double>(n) / fs;
      a[i] = static_cast<float>(
          0.5 * std::cos(2.0 * std::numbers::pi * frequency_a * time));
      b[i] = static_cast<float>(
          0.25 * std::cos(2.0 * std::numbers::pi * frequency_b * time));
    }
  };
  for (double time = 0.0; time < 0.5; time += block / fs) {
    fill();
    spectrogram->push(a, b);
    spectrogram->render(columns);
  }

  for (auto _ : state) {
    state.PauseTiming();
    fill();
    state.ResumeTiming();
    spectrogram->push(a, b);
    spectrogram->render(columns);
    benchmark::DoNotOptimize(columns.data());
    benchmark::ClobberMemory();
  }
  state.SetLabel("Fs=48 kHz, Tw=40 ms, o=75 %, H=10 ms, P=" +
                 std::to_string(width));
  state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_Spectrogram_Column)
    ->ArgNames({"P"})
    ->Args({256})
    ->Args({1000})
    ->Args({2000})
    ->Unit(benchmark::kMicrosecond);

BENCHMARK_MAIN();
