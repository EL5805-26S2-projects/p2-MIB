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

#include <benchmark/benchmark.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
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

BENCHMARK_MAIN();
