/* Etapa de la ruta B con dos copias y crossfade al reconfigurarla.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los cuatro adaptadores suavizados de la ruta B (filtro de
 * red, ecualizador, volumen y retardo) repetían casi línea por línea la
 * preparación, el reinicio y el ciclo de mezcla; esta plantilla los reúne
 * en un solo lugar para evitar la duplicación (penalización de calidad del
 * enunciado) sin cambiar su comportamiento.
 */

/**
 * @file crossfaded_stage.h
 * @brief Two copies of a processing stage that crossfade when the stage is
 *        reconfigured or bypassed, without allocating in the audio thread.
 */

#ifndef DSP_CROSSFADED_STAGE_H
#define DSP_CROSSFADED_STAGE_H

#include <array>
#include <atomic>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>

#include "dsp/transition_mixer.h"

namespace dsp {

/**
 * @class crossfaded_stage
 * @brief Runs two prepared copies of @p Stage and moves smoothly from one
 *        configuration to the next, and between processed and dry signal.
 *
 * @details
 * Changing the coefficients of a filter, a gain or a delay in the middle
 * of the stream produces a step in the output that is heard as a click.
 * This class avoids it with two copies of the stage that always process
 * the same input:
 *
 * - the @e active copy holds the configuration currently heard;
 * - when the GUI requests a change (request_change()), the audio thread
 *   writes the new configuration into the other copy, the @e candidate,
 *   and crossfades from the active output @f$y_a@f$ to the candidate
 *   output @f$y_c@f$ during @c change_seconds:
 *   @f[ y[n] = y_a[n] + \beta[n]\,(y_c[n] - y_a[n]), \quad
 *       \beta \text{ from } 0 \text{ to } 1. @f]
 *   When the ramp ends the candidate becomes the active copy.
 *
 * Because both copies process every block, the candidate already holds
 * the recent input in its state (filter memories, delay line) when it is
 * heard, so the crossfade does not reveal a cold start.
 *
 * Enabling or disabling the stage is a second ramp, of @c bypass_seconds,
 * on the wet fraction @f$w@f$ that mixes the input @f$x@f$ with the
 * processed signal @f$y@f$:
 * @f[ \text{out}[n] = x[n] + w[n]\,(y[n] - x[n]). @f]
 *
 * @par Threads
 * request_change() and set_enabled() are called from the GUI thread; they
 * only touch atomics.  prepare() and reset() run while the stream is
 * stopped.  process() runs in the audio thread and neither allocates nor
 * locks (NFR-1).  The new parameters are read by the @c configure
 * callable that the owner passes to process(); it must store them in its
 * own atomics @e before calling request_change(), whose release ordering
 * makes them visible to the audio thread.
 *
 * @par Requirements on Stage
 * @c prepare(rate, block), @c reset(), @c set_enabled(bool) and
 * @c process(std::span<const float>, std::span<float>), as provided by the
 * stages of Project 1 derived from @c dsp::audio_processor<float>.
 *
 * @tparam Stage Processing stage to duplicate.
 */
template <typename Stage>
class crossfaded_stage {
 public:
  /**
   * @brief Builds the pair with its ramp durations.
   * @param change_seconds   Crossfade between configurations, in seconds.
   * @param bypass_seconds   Ramp of the wet fraction when the stage is
   *                         enabled or disabled, in seconds.
   * @param enabled          Whether the stage starts enabled.
   */
  explicit crossfaded_stage(double change_seconds = 0.020,
                            double bypass_seconds = 0.020,
                            bool enabled = false) noexcept
      : change_(change_seconds), bypass_(bypass_seconds), enabled_(enabled) {}

  /**
   * @brief Prepares both copies for the stream and applies the current
   *        configuration to them.
   *
   * Runs outside the audio thread: it sizes the scratch buffers.
   *
   * @param sample_rate     Sampling rate in Hz; must be positive.
   * @param max_block_size  Largest block process() will receive.
   * @param configure       Callable @c void(Stage&) that writes the current
   *                        parameters into one copy.
   * @throws std::invalid_argument if @p sample_rate or @p max_block_size is
   *         zero.
   */
  template <typename Configure>
  void prepare(std::size_t sample_rate, std::size_t max_block_size,
               Configure&& configure) {
    if (sample_rate == 0 || max_block_size == 0) {
      throw std::invalid_argument("crossfaded_stage: invalid stream geometry");
    }
    sample_rate_ = sample_rate;
    for (std::size_t i = 0; i < stages_.size(); ++i) {
      stages_[i].prepare(sample_rate, max_block_size);
      configure(stages_[i]);
      // Both copies always process: the bypass is done here, with a ramp.
      stages_[i].set_enabled(true);
      scratch_[i].resize(max_block_size);
    }
    restart();
  }

  /**
   * @brief Clears the state of both copies and applies the current
   *        configuration without any ramp in progress.
   * @param configure  Same callable as in prepare().
   */
  template <typename Configure>
  void reset(Configure&& configure) {
    for (Stage& stage : stages_) {
      stage.reset();
      configure(stage);
      stage.set_enabled(true);
    }
    restart();
  }

  /**
   * @brief Marks that the parameters changed (GUI thread).
   *
   * The owner stores the new parameters first; the next process() call
   * that is not in the middle of a crossfade starts one towards them.
   * Several requests during a crossfade collapse into one.
   */
  void request_change() noexcept {
    revision_.fetch_add(1, std::memory_order_release);
  }

  /// @brief Enables or disables the stage with a ramp (GUI thread).
  void set_enabled(bool enabled) noexcept {
    enabled_.store(enabled, std::memory_order_relaxed);
  }

  /// @brief Whether the stage is enabled, as last requested.
  [[nodiscard]] bool is_enabled() const noexcept {
    return enabled_.load(std::memory_order_relaxed);
  }

  /**
   * @brief Processes one block (audio thread).
   *
   * @param in         Input block; its size must not exceed the
   *                   @c max_block_size given to prepare().
   * @param out        Output block of the same size as @p in.
   * @param configure  Same callable as in prepare(); called only when a
   *                   change starts, on the candidate copy.
   */
  template <typename Configure>
  void process(std::span<const float> in, std::span<float> out,
               Configure&& configure) {
    // A change requested while a crossfade is running waits for it to end,
    // so the heard output never jumps between two half-mixed states.
    if (revision_.load(std::memory_order_acquire) != applied_revision_ &&
        !change_.active()) {
      candidate_ = 1 - active_;
      configure(stages_[candidate_]);
      applied_revision_ = revision_.load(std::memory_order_acquire);
      change_.start();  // beta from 0 to 1
    }

    // Both copies process the same input so the candidate is always warm.
    for (std::size_t i = 0; i < stages_.size(); ++i) {
      stages_[i].process(in, std::span<float>(scratch_[i].data(), in.size()));
    }

    const float requested_wet =
        enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
    if (requested_wet != wet_target_) {
      wet_target_ = requested_wet;
      // Starts from the current wet fraction, even in the middle of a ramp.
      bypass_.start(wet_, wet_target_);
    }

    for (std::size_t n = 0; n < in.size(); ++n) {
      const float beta = change_.active() ? change_.next() : 1.0F;
      if (!change_.active()) {
        active_ = candidate_;  // the crossfade ended: the candidate is heard
      }
      // y = y_a + beta (y_c - y_a)
      const float processed =
          scratch_[active_][n] +
          beta * (scratch_[candidate_][n] - scratch_[active_][n]);
      wet_ = bypass_.active() ? bypass_.next() : wet_target_;
      // out = x + w (y - x)
      out[n] = in[n] + wet_ * (processed - in[n]);
    }
  }

 private:
  /// @brief Leaves both ramps idle with the wet fraction at its target.
  void restart() noexcept {
    change_.prepare(sample_rate_);
    bypass_.prepare(sample_rate_);
    active_ = 0;
    candidate_ = 1;
    applied_revision_ = revision_.load(std::memory_order_acquire);
    wet_ = enabled_.load(std::memory_order_relaxed) ? 1.0F : 0.0F;
    wet_target_ = wet_;
    bypass_.reset(wet_);
  }

  std::array<Stage, 2> stages_;                ///< Active and candidate.
  std::array<std::vector<float>, 2> scratch_;  ///< Output of each copy.
  transition_mixer change_;                    ///< Ramp of beta.
  transition_mixer bypass_;                    ///< Ramp of the wet part.
  std::atomic<bool> enabled_;                  ///< Requested by the GUI.
  std::atomic<unsigned> revision_{0};          ///< Changes requested.
  unsigned applied_revision_{0};               ///< Last change applied.
  std::size_t sample_rate_{0};                 ///< F_s from prepare().
  std::size_t active_{0};                      ///< Copy being heard.
  std::size_t candidate_{1};                   ///< Copy fading in.
  float wet_{0.0F};                            ///< Current wet fraction.
  float wet_target_{0.0F};                     ///< Wet fraction requested.
};

}  // namespace dsp

#endif  // DSP_CROSSFADED_STAGE_H
