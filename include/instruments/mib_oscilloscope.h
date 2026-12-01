/* Osciloscopio de dos canales del grupo (esqueleto inicial).
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Que la factory devuelva desde el inicio la clase propia del
 * grupo (CON-2); el cálculo de los cuadros se implementa en M1.
 *
 * Modificación: historial de los últimos 10 s de A y B.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los cuadros se arman alrededor del disparo y se exploran con
 * el osciloscopio detenido, así que necesitan la señal reciente de ambos
 * canales (FR-6, FR-7, M1-01).
 */

/**
 * @file mib_oscilloscope.h
 * @brief The group's two-channel oscilloscope.
 */

#ifndef INSTRUMENTS_MIB_OSCILLOSCOPE_H
#define INSTRUMENTS_MIB_OSCILLOSCOPE_H

#include <array>
#include <span>

#include "dsp/sample_history.h"
#include "instruments/oscilloscope.h"

namespace instruments {

/**
 * @class mib_oscilloscope
 * @brief The group's oscilloscope; make_oscilloscope() creates it.
 *
 * @details
 * Keeps the last HISTORY_SECONDS of channels A and B in one
 * dsp::sample_history per channel.  Both histories receive the same
 * number of samples on every push(), so the sample with absolute index n
 * of A and the one of B were taken at the same instant t = n / F_s.
 *
 * While stopped (scope_settings::running false) the histories are frozen:
 * push() ignores new samples, so the last signal stays available to be
 * explored with other scales and displacements (FR-7).  When the
 * oscilloscope runs again the histories start over (see configure()).
 *
 * The frames are not computed yet: render() hands over nothing until the
 * trigger and the trace are added (M1-02 to M1-05).
 */
class mib_oscilloscope final : public oscilloscope {
 public:
  /// Seconds of signal the user can explore (FR-6 asks for at least 10).
  static constexpr double HISTORY_SECONDS = 10.0;
  /// Extra seconds kept beyond HISTORY_SECONDS, so a screen that ends at
  /// the oldest explorable instant still has the samples the interpolation
  /// kernel reads around it.
  static constexpr double HISTORY_MARGIN_SECONDS = 0.5;

  /**
   * @brief Sizes the histories for @p sample_rate and discards any signal
   *        received before.
   * @param sample_rate  Sampling rate F_s, in Hz; finite and positive.
   * @throws std::invalid_argument if @p sample_rate is not finite and
   *         positive.
   */
  void prepare(double sample_rate) override;

  /**
   * @brief Applies @p settings from now on.
   *
   * Going from stopped to running empties the histories, so the signal
   * received after the restart is never joined to the old one.
   * @param settings  New settings (copied).
   */
  void configure(const scope_settings& settings) override;

  /**
   * @brief Appends the next samples of A and B to the histories.
   *
   * Ignored while stopped.
   * @param a  Samples of channel A.
   * @param b  Samples of channel B, as many as @p a.
   */
  void push(std::span<const float> a, std::span<const float> b) override;

  /// @brief Hands over no frame yet (see the class description).
  bool render(scope_frame& frame) override;

  /// @brief Proposes the current settings until M1-06 adds the autoscale.
  [[nodiscard]] scope_settings autoscale() override;

  /// @brief Does nothing until the trigger modes are added (M1-03).
  void rearm() override;

  /**
   * @brief Recent samples of channel @p c (operation added to the
   *        interface, CON-2).
   * @param c  Channel A or B.
   * @return The history of that channel; index n was taken at n / F_s
   *         after the last prepare() or restart.
   */
  [[nodiscard]] const dsp::sample_history& history(channel c) const noexcept {
    return history_[index(c)];
  }

  /// @brief Sampling rate given to prepare(), in Hz (0 before it).
  [[nodiscard]] double sample_rate() const noexcept {
    return sample_rate_;
  }

 private:
  /// Sampling rate F_s given to prepare(), in Hz.
  double sample_rate_ = 0.0;
  /// Settings given to configure().
  scope_settings settings_;
  /// Recent samples of A and B, indexed with index(channel).
  std::array<dsp::sample_history, CHANNEL_COUNT> history_;
};

}  // namespace instruments

#endif  // INSTRUMENTS_MIB_OSCILLOSCOPE_H
