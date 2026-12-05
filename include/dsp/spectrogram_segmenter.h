/* Segmentador de ventanas con traslape del espectrograma: una columna por
 * cada avance H, con el instante en el centro de su ventana.
 *
 * Generado por: Big Pickle (OpenCode)
 * Guiado por: el grupo (EL5805)
 * Razón guía: #38 (FR-17, NFR-19, NFR-20): separar la cadencia temporal del
 * cálculo espectral, acumulando la parte fraccionaria del avance para no
 * acumular error y reconfigurar sin duplicar ni saltar columnas.
 */

/**
 * @file spectrogram_segmenter.h
 * @brief Windows of a spectrogram, their hop and the instant of each column.
 */

#ifndef DSP_SPECTROGRAM_SEGMENTER_H
#define DSP_SPECTROGRAM_SEGMENTER_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dsp {

/**
 * @class spectrogram_segmenter
 * @brief Divides the incoming signal into windows of N samples that
 *        advance H = (1 - o) N samples, and gives the centre of each
 *        window as the instant of its column.
 *
 * @details
 * The segmenter does not keep samples: it only decides which windows are
 * complete.  The caller pushes the number of samples received so far and
 * copies the samples of each window from its own history.
 *
 * The centre of each window advances H = (1 - o) N samples, accumulated in
 * double so the fractional part of H is not lost.  The start of the window
 * is that centre minus (N - 1) / 2, rounded to the nearest sample; its
 * instant is the centre of the samples actually used, at most half a sample
 * away from the ideal `k H + (N - 1) / 2`.
 *
 * DESIGN LORE: On a change of N or H the schedule continues from the last
 * column handed over: with a new hop its centre is one new hop later, and
 * a change of length alone keeps the pending centre.  Scheduling centres,
 * not starts, is what keeps the instants of consecutive columns ordered and
 * spaced by the new H when the window length changes too.  A reconfiguration
 * therefore never repeats a column nor leaves a hole wider than the new hop.
 * The first window starts at sample 0, so the first column is centred at
 * (N - 1) / (2 F_s).
 */
class spectrogram_segmenter {
 public:
  /// @brief A complete window chosen by the segmenter.
  struct window {
    /// Absolute index of its first sample.
    std::int64_t first = 0;
    /// Centre of the window, in seconds since prepare().
    double center = 0.0;
  };

  spectrogram_segmenter() = default;

  /**
   * @brief Sets the sampling rate and forgets the windows handed over so
   *        far.
   * @param sample_rate  F_s, in Hz; must be finite and positive.
   */
  void prepare(double sample_rate);

  /**
   * @brief Sets the window length and the hop, in samples.
   *
   * @p window_length must be at least 1 and @p hop_samples positive.  A
   * hop shorter than one sample is raised to one sample: two consecutive
   * columns cannot start at the same sample.  On a change of hop the centre
   * of the next window is one new hop after the last one handed over; a
   * change of length alone keeps that centre.
   */
  void configure(std::size_t window_length, double hop_samples);

  /**
   * @brief Appends to @p out every window complete at @p available_samples.
   *
   * @param available_samples  Samples received so far, counted from the
   *                           prepare() call: the windows with
   *                           first + window_length() <= that value are
   *                           available.
   * @param out                Windows appended, oldest first.
   */
  void consume(std::int64_t available_samples, std::vector<window>& out);

  /// @brief N: samples per window.
  [[nodiscard]] std::size_t window_length() const noexcept {
    return window_length_;
  }

  /// @brief H: advance between windows, in samples.
  [[nodiscard]] double hop_samples() const noexcept {
    return hop_samples_;
  }

 private:
  double sample_rate_ = 0.0;
  std::size_t window_length_ = 0;
  double hop_samples_ = 0.0;
  /// Centre of the next window, in samples, without rounding.
  double next_center_ = 0.0;
  /// Centre of the last window handed over, in samples.
  double last_center_ = 0.0;
  /// Whether at least one window was handed over since prepare().
  bool emitted_ = false;
};

}  // namespace dsp

#endif  // DSP_SPECTROGRAM_SEGMENTER_H
