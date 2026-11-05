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

#include <benchmark/benchmark.h>

#include <cstdint>
#include <vector>

#include "dsp/volume.h"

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

BENCHMARK_MAIN();
