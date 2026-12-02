/* Estimador espectral del método híbrido.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, ver include/dsp/spectrum_estimator.h.
 */

/**
 * @file spectrum_estimator.cpp
 * @brief Implementation of dsp::spectrum_estimator.
 */

#include "dsp/spectrum_estimator.h"

#include <algorithm>
#include <cassert>

#include "dsp/fft_size.h"

namespace dsp {

spectrum_estimator::spectrum_estimator(const frequency_grid& grid,
                                       std::size_t window_length)
    : window_{window_length},
      plan_{grid, real_fft_size(ZERO_PADDING_FACTOR * window_length)},
      scale_{static_cast<float>(window_.amplitude_scale())},
      windowed_(window_length) {
  if (plan_.uses_fft()) {
    fft_.emplace(plan_.fft_length());
    std::ranges::fill(fft_->signal(), 0.0F);
  }
  const double fs = grid.sample_rate();
  std::size_t raw_size = plan_.bin_count();
  chirps_.reserve(plan_.segments().size());
  for (const chirp_segment& s : plan_.segments()) {
    chirps_.emplace_back(window_length, s.points, s.start / fs, s.step / fs);
    raw_size += s.points;
  }
  raw_.resize(raw_size);
}

void spectrum_estimator::compute(std::span<const float> samples,
                                 std::span<complex_type> out) {
  assert(samples.size() == window_length());
  assert(out.size() == plan_.size());
  window_.apply(samples, windowed_);

  std::span<complex_type> raw{raw_};
  if (fft_) {
    // The tail of signal() stays zero: forward() does not write it.
    std::ranges::copy(windowed_, fft_->signal().begin());
    fft_->forward();
    const auto bins =
        fft_->spectrum().subspan(plan_.first_bin(), plan_.bin_count());
    std::ranges::copy(bins, raw.begin());
    raw = raw.subspan(bins.size());
  }
  for (chirp_z& c : chirps_) {
    c.compute(windowed_, raw.first(c.points()));
    raw = raw.subspan(c.points());
  }

  const std::span<const std::size_t> source = plan_.source();
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = raw_[source[i]] * scale_;
  }
}

}  // namespace dsp
