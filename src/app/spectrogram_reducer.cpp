/* Reducción del espectrograma a la imagen de la pantalla.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: Mariano Mora
 * Razón guía: #40 (FR-16, FR-18, NFR-21), ver
 * include/app/spectrogram_reducer.h.
 */

/**
 * @file spectrogram_reducer.cpp
 * @brief Implementation of the maximum-per-time-pixel reduction.
 */

#include "app/spectrogram_reducer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace app {

void spectrogram_reducer::configure(const spectrogram_display& display) {
  const spectrogram_display clean = sanitize(display);
  if (clean.visible_seconds == display_.visible_seconds &&
      clean.time_bins == display_.time_bins) {
    return;
  }
  display_ = clean;
  bin_seconds_ =
      display_.visible_seconds / static_cast<double>(display_.time_bins);
  // The bins were anchored to the old grid: they cannot be reused.
  bins_.clear();
  frequency_points_ = 0;
}

void spectrogram_reducer::set_visible(
    const std::array<bool, instruments::CHANNEL_COUNT>& visible) {
  if (visible_ == visible) {
    return;
  }
  visible_ = visible;
  bins_.clear();
  frequency_points_ = 0;
}

void spectrogram_reducer::reset() {
  bins_.clear();
  frequency_points_ = 0;
}

/**
 * @brief Adds the columns to their absolute time bins and trims old bins.
 * @details
 * A column belongs to one bin by its centre.  All the columns of a bin are
 * combined with an element-wise maximum, which is what keeps a peak that
 * lasts a single window visible after the reduction (NFR-21).
 */
void spectrogram_reducer::append(
    std::span<const instruments::spectrogram_column> columns) {
  if (!(bin_seconds_ > 0.0)) {
    return;
  }
  for (const instruments::spectrogram_column& column : columns) {
    if (!std::isfinite(column.time)) {
      continue;
    }
    // P comes from any visible channel: both share the same frequency axis.
    std::size_t points = 0;
    for (std::size_t ch = 0; ch < instruments::CHANNEL_COUNT; ++ch) {
      if (visible_[ch] && !column.magnitudes[ch].empty()) {
        points = column.magnitudes[ch].size();
        break;
      }
    }
    if (points == 0) {
      continue;
    }
    if (frequency_points_ == 0) {
      frequency_points_ = points;
    }
    if (points != frequency_points_) {
      continue;  // A column computed with another P cannot share the grid.
    }

    const auto index =
        static_cast<std::int64_t>(std::floor(column.time / bin_seconds_));
    if (!bins_.empty() && index < bins_.back().index) {
      continue;  // render() hands the columns over oldest first.
    }
    if (bins_.empty() || index > bins_.back().index) {
      bins_.push_back(bin{index, {}});
    }
    bin& target = bins_.back();
    for (std::size_t ch = 0; ch < instruments::CHANNEL_COUNT; ++ch) {
      if (!visible_[ch] || column.magnitudes[ch].empty()) {
        continue;
      }
      std::vector<float>& magnitudes = target.magnitudes[ch];
      if (magnitudes.empty()) {
        magnitudes.assign(frequency_points_, 0.0f);
      }
      for (std::size_t k = 0; k < frequency_points_; ++k) {
        const float value = column.magnitudes[ch][k];
        if (value > magnitudes[k]) {
          magnitudes[k] = value;
        }
      }
    }
  }

  // Only the bins that can still appear on screen are kept: the image never
  // grows with the duration of the signal.
  if (bins_.empty()) {
    return;
  }
  const auto newest = bins_.back().index;
  const auto first = std::max<std::int64_t>(
      0, newest - static_cast<std::int64_t>(display_.time_bins) + 1);
  while (!bins_.empty() && bins_.front().index < first) {
    bins_.pop_front();
  }
}

/**
 * @brief Builds the image from the bins that fall in the visible window.
 * @details
 * The window is `time_bins` consecutive bins.  Until the signal has filled
 * it, the window starts at bin 0 and the newest data grows from the left;
 * afterwards the window advances with the newest bin, so the image scrolls.
 */
void spectrogram_reducer::build(spectrogram_frame& frame) const {
  frame.start_time = 0.0;
  frame.end_time = 0.0;
  frame.bin_seconds = bin_seconds_;
  frame.time_bins = display_.time_bins;
  frame.frequency_points = frequency_points_;
  frame.peak = {};
  for (std::vector<float>& magnitudes : frame.magnitudes) {
    magnitudes.clear();
  }
  if (bins_.empty() || frequency_points_ == 0) {
    return;
  }

  const auto newest = bins_.back().index;
  const auto first = std::max<std::int64_t>(
      0, newest - static_cast<std::int64_t>(display_.time_bins) + 1);
  frame.start_time = static_cast<double>(first) * bin_seconds_;
  frame.end_time = static_cast<double>(
                       first + static_cast<std::int64_t>(display_.time_bins)) *
                   bin_seconds_;

  const std::size_t points = frequency_points_;
  const std::size_t pixels = display_.time_bins * points;
  for (std::size_t ch = 0; ch < instruments::CHANNEL_COUNT; ++ch) {
    if (visible_[ch]) {
      frame.magnitudes[ch].assign(pixels, 0.0f);
    }
  }

  for (const bin& source : bins_) {
    const auto offset = source.index - first;
    if (offset < 0 || offset >= static_cast<std::int64_t>(display_.time_bins)) {
      continue;
    }
    const std::size_t pixel = static_cast<std::size_t>(offset);
    for (std::size_t ch = 0; ch < instruments::CHANNEL_COUNT; ++ch) {
      if (!visible_[ch] || source.magnitudes[ch].size() != points) {
        continue;
      }
      float* destination = frame.magnitudes[ch].data() + pixel * points;
      const float* values = source.magnitudes[ch].data();
      for (std::size_t k = 0; k < points; ++k) {
        if (values[k] > destination[k]) {
          destination[k] = values[k];
        }
      }
    }
  }

  for (std::size_t ch = 0; ch < instruments::CHANNEL_COUNT; ++ch) {
    if (!visible_[ch]) {
      continue;
    }
    float peak = 0.0f;
    for (const float value : frame.magnitudes[ch]) {
      if (value > peak) {
        peak = value;
      }
    }
    frame.peak[ch] = peak;
  }
}

}  // namespace app
