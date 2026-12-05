/* Segmentador de ventanas con traslape del espectrograma: una columna por
 * cada avance H, con el instante en el centro de su ventana.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: el grupo (EL5805)
 * Razón guía: #38 (FR-17, NFR-19, NFR-20).
 */

/**
 * @file spectrogram_segmenter.cpp
 * @brief Implementation of the spectrogram window segmenter.
 */

#include "dsp/spectrogram_segmenter.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dsp {

void spectrogram_segmenter::prepare(double sample_rate) {
  if (!std::isfinite(sample_rate) || sample_rate <= 0.0) {
    throw std::invalid_argument("spectrogram_segmenter: invalid sample rate");
  }
  sample_rate_ = sample_rate;
  next_center_ = 0.0;
  last_center_ = 0.0;
  emitted_ = false;
}

void spectrogram_segmenter::configure(std::size_t window_length,
                                      double hop_samples) {
  if (window_length == 0 || !std::isfinite(hop_samples) || hop_samples <= 0.0) {
    return;
  }
  // A column cannot advance by less than a sample: rounding would make two
  // columns share their samples.
  hop_samples = std::max(hop_samples, 1.0);
  const bool new_hop = hop_samples != hop_samples_;
  window_length_ = window_length;
  hop_samples_ = hop_samples;
  if (!emitted_) {
    // The first window starts at sample 0.
    next_center_ = static_cast<double>(window_length_ - 1) * 0.5;
  } else if (new_hop) {
    // Continue one new hop after the last column, so changing the window
    // or the overlap neither repeats a column nor leaves a hole.
    next_center_ = last_center_ + hop_samples_;
  }
}

void spectrogram_segmenter::consume(std::int64_t available_samples,
                                    std::vector<window>& out) {
  if (sample_rate_ <= 0.0 || window_length_ == 0 || hop_samples_ <= 0.0) {
    return;
  }
  const auto length = static_cast<std::int64_t>(window_length_);
  const double half = static_cast<double>(window_length_ - 1) * 0.5;
  while (true) {
    const double scheduled = next_center_;
    const auto ideal_first =
        static_cast<std::int64_t>(std::llround(scheduled - half));
    auto first = ideal_first;
    if (first < 0) {
      first = 0;
    }
    double center = static_cast<double>(first) + half;
    if (emitted_ && center <= last_center_) {
      // A much longer window would otherwise centre its first column before
      // the previous one: move its start just enough to keep the order.
      const auto min_first =
          static_cast<std::int64_t>(std::ceil(last_center_ + 0.5 - half));
      if (first < min_first) {
        first = min_first;
        center = static_cast<double>(first) + half;
      }
    }
    if (first + length > available_samples) {
      break;
    }
    out.push_back({first, center / sample_rate_});
    last_center_ = center;
    emitted_ = true;
    if (first == ideal_first) {
      next_center_ += hop_samples_;
    } else {
      next_center_ = center + hop_samples_;
    }
  }
}

}  // namespace dsp
