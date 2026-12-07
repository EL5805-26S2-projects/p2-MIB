/**
 * @file equalizer.cpp
 * @brief Equalizer stage — plumbing provided, DSP left as student exercise.
 * @version v0.4.0
 *
 * Copyright (C) 2023-2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 *
 * 3. Neither the name of the authors nor the names of its contributors
 *    may be used to endorse or promote products derived from this
 *    software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

/* Implementación del ecualizador: aplicación de ganancias por banda sobre el banco
 * paralelo, control de bypass y manejo de valores no finitos.
 *
 * Generado por: Agentic de OpenCode
 * Guiado por: Mariano Mora
 * Razón guía: Las ganancias se validan y limitan a un rango acotado antes de tocar los
 * coeficientes (descartando NaN/Inf que std::clamp no neutraliza) para que un parámetro
 * corrupto no propague valores no finitos al camino de audio; el bypass es transparente
 * y todo el proceso trabaja sobre buffers preasignados, sin alojar memoria en process(),
 * de modo que la etapa sigue siendo apta para tiempo real.
 *
 * Modificación: bandas sobre 0,45 Fs descartadas y miembro sin uso eliminado.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Evitar la banda degenerada en w0 = pi o con alias cuando la
 * frecuencia de muestreo es baja (CON-6), para el Proyecto 2. 
 *
 * Modificación: el diseño de las bandas pasa a dsp::equalizer_design.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #35 (M3-05): el filtro y su respuesta teórica salen del mismo
 * código (SSOT); band_sos(), band_fits() y branch_weight() se trasladaron
 * sin cambiar sus fórmulas.
 */

#include "dsp/equalizer.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <type_traits>

#include "dsp/equalizer_design.h"

namespace dsp {

namespace {

/// Coefficients per second-order section, in filter_bank's SOS order.
constexpr std::size_t kSosSize = 6;

/// Milliseconds to seconds, for turning EQ_FADE_MS into a sample count.
constexpr double kMillisecondsPerSecond = 1000.0;

}  // namespace

// ---------------------------------------------------------------------------
// Configuration (control thread — the only place that may allocate)
// ---------------------------------------------------------------------------

template <SampleConcept SampleType>
void equalizer<SampleType>::on_prepare(std::size_t sample_rate,
                                       std::size_t max_block_size) {
  assert(sample_rate > 0);

  // Eleven branches: 0 carries the dry signal, 1..10 carry the extractors.
  bank_.configure(EQ_NUM_BANDS + 1);
  load_branch_filters(sample_rate);

  // The dry branch is the reference of the whole summation: its weight is
  // pinned to unity and no slider can reach it.
  bank_.set_branch_gain(0, FILTER_BANK_GAIN_UNITY);
  for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
    bank_.set_branch_gain(
        band + 1, equalizer_design::branch_weight(
                      band_gains_db_[band].load(std::memory_order_relaxed)));
  }
  // The bank is always ready; this stage owns the bypass and expresses it by
  // zeroing the cross-fade, which leaves the dry branch as the only signal.
  bank_.set_enabled(true);
  bank_.prepare(sample_rate, max_block_size);

  scratch_.assign(std::max<std::size_t>(max_block_size, 1), SampleType{});
  fade_samples_ = std::max<std::size_t>(
      1, static_cast<std::size_t>(static_cast<double>(sample_rate) *
                                  static_cast<double>(EQ_FADE_MS) /
                                  kMillisecondsPerSecond));
  fade_ = fade{};
}

template <SampleConcept SampleType>
void equalizer<SampleType>::load_branch_filters(std::size_t sample_rate) {
  std::array<SampleType, kSosSize> sos{};

  // Branch 0 — dry path.  An identity section (b0 = 1, every other
  // coefficient zero) makes the biquad's FIR/IIR helpers reduce to y = x
  // exactly, so the branch is a sample-for-sample copy of the input.
  sos[0] = to_sample(1.0);
  sos[1] = to_sample(0.0);
  sos[2] = to_sample(0.0);
  sos[3] = to_sample(1.0);
  sos[4] = to_sample(0.0);
  sos[5] = to_sample(0.0);
  bank_.set_branch_sos(0, std::span<const SampleType>(sos));

  // Branches 1..10 — one constant-Q band-pass extractor per band, designed
  // by dsp::equalizer_design (RBJ band-pass with unit peak at the centre),
  // the same code that computes the theoretical response.  A band above
  // EQ_MAX_BAND_RATIO * F_s gets a null section, so its branch outputs zero
  // whatever weight its slider sets.
  const auto fs = static_cast<double>(sample_rate);
  for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
    const equalizer_design::sos_row design =
        equalizer_design::band_sos(band, fs);
    for (std::size_t i = 0; i < kSosSize; ++i) {
      sos[i] = to_sample(design[i]);
    }
    bank_.set_branch_sos(band + 1, std::span<const SampleType>(sos));
  }
}

template <SampleConcept SampleType>
bool equalizer<SampleType>::is_band_active(std::size_t band) const noexcept {
  return equalizer_design::band_fits(band,
                                     static_cast<double>(this->sample_rate()));
}

template <SampleConcept SampleType>
SampleType equalizer<SampleType>::to_sample(double value) noexcept {
  if constexpr (std::same_as<SampleType, float>) {
    return static_cast<float>(value);
  } else {
    // Q1.15 saturates: a 31.5 Hz section needs a1 ≈ -2, outside the range of
    // a 16-bit coefficient.  biquad<q15_t>::process() is a stub in this
    // framework, so the value is clamped rather than silently rescaled —
    // see equalizer.md §7.
    return fixed_point::to_q15(static_cast<float>(value));
  }
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

template <SampleConcept SampleType>
void equalizer<SampleType>::reset() {
  bank_.reset();
  for (auto& gain : band_gains_db_) {
    gain.store(0.0f, std::memory_order_relaxed);
  }
  // A reset before prepare() would find an unconfigured bank, whose
  // set_branch_gain() throws; there are no weights to zero in that case.
  if (bank_.num_branches() != 0) {
    for (std::size_t band = 0; band < EQ_NUM_BANDS; ++band) {
      bank_.set_branch_gain(band + 1, 0.0f);
    }
  }
  // Start fully dry.  update_fade() glides back up on the next block if the
  // stage is still enabled, so this is a fade-in rather than a dead stage.
  fade_ = fade{};
}

template <SampleConcept SampleType>
void equalizer<SampleType>::set_band_gain_db(std::size_t band, float gain_db) {
  if (band >= EQ_NUM_BANDS) {
    return;
  }
  // std::clamp passes NaN straight through, and a NaN (or an infinite
  // slider push) would poison the branch weight; drop it, as delay_line
  // and hum_filter do with their own controls.
  if (!std::isfinite(gain_db)) {
    return;
  }
  const float clamped = std::clamp(gain_db, EQ_GAIN_MIN_DB, EQ_GAIN_MAX_DB);
  band_gains_db_[band].store(clamped, std::memory_order_relaxed);
  if (bank_.num_branches() == 0) {
    return;  // not prepared yet; on_prepare() pushes the stored gain later
  }
  // filter_bank clamps to +/-FILTER_BANK_GAIN_MAX, which must exceed
  // 10^(EQ_GAIN_MAX_DB/20) - 1 = 9; the ±10 limit leaves room for that.
  bank_.set_branch_gain(band + 1, equalizer_design::branch_weight(clamped));
}

template <SampleConcept SampleType>
float equalizer<SampleType>::get_band_gain_db(std::size_t band) const {
  if (band >= EQ_NUM_BANDS) {
    return 0.0f;
  }
  return band_gains_db_[band].load(std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
// Real-time path — no allocation, no locks, no transcendental functions
// ---------------------------------------------------------------------------

template <SampleConcept SampleType>
void equalizer<SampleType>::update_fade() noexcept {
  const float target = enabled_.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
  if (target == fade_.target) {
    return;  // nothing moved since the last block
  }
  fade_.target = target;
  fade_.remaining = fade_samples_;
  fade_.step = (target - fade_.current) / static_cast<float>(fade_samples_);
}

template <SampleConcept SampleType>
float equalizer<SampleType>::next_fade_position() noexcept {
  if (fade_.remaining == 0) {
    return fade_.current;
  }
  fade_.current += fade_.step;
  if (--fade_.remaining == 0) {
    fade_.current = fade_.target;  // land exactly on the target
  }
  return fade_.current;
}

template <SampleConcept SampleType>
void equalizer<SampleType>::crossfade(std::span<const SampleType> in,
                                      std::span<SampleType> out) {
  const SampleType* const wet = scratch_.data();
  for (std::size_t i = 0; i < in.size(); ++i) {
    const float mix = next_fade_position();
    if constexpr (std::same_as<SampleType, float>) {
      // Both endpoints are exact: mix = 1 yields wet, mix = 0 yields in.
      out[i] = ((1.0f - mix) * in[i]) + (mix * wet[i]);
    } else {
      const gain_q12_t dry = fixed_point::to_gain_q12(1.0f - mix);
      const gain_q12_t full = fixed_point::to_gain_q12(mix);
      out[i] = fixed_point::add_q15(fixed_point::apply_gain_q15(in[i], dry),
                                    fixed_point::apply_gain_q15(wet[i], full));
    }
  }
}

template <SampleConcept SampleType>
void equalizer<SampleType>::process(std::span<const SampleType> in,
                                    std::span<SampleType> out) {
  assert(in.size() == out.size());
  if (in.empty()) {
    return;
  }

  update_fade();

  if (fade_.remaining == 0) {
    if (fade_.current == 0.0f) {
      // Bypassed and settled: copy, so the output is bit-identical to the
      // input and the bank does no work at all.
      std::memcpy(out.data(), in.data(), in.size_bytes());
      return;
    }
    // Engaged and settled: the bank writes straight into out, which may even
    // alias in — every branch reads the input chunk before the accumulator
    // is stored.
    bank_.process(in, out);
    return;
  }

  // Mid-transition.  The bank cannot write into out (the dry input is still
  // needed for the blend), so it fills the scratch buffer instead.  Chunks
  // are bounded by the scratch capacity, which prepare() sized to the stream
  // geometry; the loop only runs more than once for oversized blocks.
  const std::size_t chunk = std::min(scratch_.size(), in.size());
  for (std::size_t offset = 0; offset < in.size(); offset += chunk) {
    const std::size_t frames = std::min(chunk, in.size() - offset);
    const std::span<const SampleType> in_block(in.data() + offset, frames);
    const std::span<SampleType> wet(scratch_.data(), frames);
    bank_.process(in_block, wet);
    crossfade(in_block, out.subspan(offset, frames));
  }
}

// ---------------------------------------------------------------------------
// Explicit instantiations
// ---------------------------------------------------------------------------
template class equalizer<float>;
template class equalizer<q15_t>;

}  // namespace dsp
