/* Enlace del osciloscopio entre la GUI y el hilo de los instrumentos:
 * configuración y órdenes de la GUI hacia el osciloscopio, y cuadros y
 * propuestas de autoescala de vuelta, sin mutex.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos son síncronos y solo los toca su hilo
 * (CON-3); la GUI no puede llamarlos directamente, así que se comunica con
 * ese hilo por búferes triples y banderas atómicas (M1-07, M1-08).
 */

/**
 * @file scope_link.h
 * @brief Lock-free channel between the GUI and the oscilloscope's thread.
 */

#ifndef APP_SCOPE_LINK_H
#define APP_SCOPE_LINK_H

#include <atomic>

#include "app/triple_buffer.h"
#include "instruments/oscilloscope.h"

namespace app {

/**
 * @class scope_link
 * @brief Everything that travels between the GUI thread and the
 *        instrument thread for the oscilloscope.
 *
 * @details
 * The oscilloscope may only be called from the instrument thread
 * (app::instrument_worker): its interface is synchronous and not thread
 * safe.  The GUI therefore never calls it; it leaves requests here and
 * picks up results from here.
 *
 * @verbatim
 *   GUI thread                                  instrument thread
 *   ----------                                  -----------------
 *   request_settings(s) --[settings_ buffer]--> take_settings() -> configure()
 *   request_rearm()     --[rearm_ flag]-------> take_rearm()    -> rearm()
 *   request_autoscale() --[autoscale_ flag]---> take_autoscale_request()
 *                                                  -> autoscale()
 *   take_autoscale()    <--[proposal_ buffer]-- publish_autoscale(p)
 *   update_frame(),     <--[frames_ buffer]---- render(frame_slot())
 *   frame()                                        -> publish_frame()
 * @endverbatim
 *
 * Every arrow is single-producer single-consumer:
 *  - values (settings, frames, proposals) go through app::triple_buffer,
 *    which hands over the newest one with one atomic exchange;
 *  - one-shot orders (rearm, autoscale) are std::atomic<bool> flags: the
 *    GUI sets them with store(true) and the instrument thread consumes
 *    them with exchange(false), which reads and clears in one step, so an
 *    order is executed exactly once even if the GUI sets it again
 *    meanwhile.
 * No mutex, no waiting: a slow repaint never delays the instruments, and
 * the instruments never block the GUI.
 *
 * Owned through std::shared_ptr by main.cpp, the worker and the window.
 */
class scope_link {
 public:
  // ----- GUI side -----

  /**
   * @brief Sends new settings to the oscilloscope.
   *
   * Only the newest settings matter: if the GUI sends several before the
   * instrument thread looks, it applies the last one.
   * @param settings  The settings to apply.
   */
  void request_settings(const instruments::scope_settings& settings);

  /// @brief Asks the oscilloscope to rearm single mode.
  void request_rearm() noexcept;

  /// @brief Asks the oscilloscope for an autoscale proposal.
  void request_autoscale() noexcept;

  /**
   * @brief Picks up the autoscale proposal, if one arrived.
   * @param proposal  Receives it when the function returns true.
   * @return True if a new proposal was copied into @p proposal.
   */
  bool take_autoscale(instruments::scope_settings& proposal);

  /**
   * @brief Takes the newest frame published, if any.
   * @return True if frame() now holds a frame not seen before.
   */
  bool update_frame() noexcept;

  /// @brief The frame taken by the last update_frame().
  [[nodiscard]] const instruments::scope_frame& frame() const noexcept {
    return frames_.read_buffer();
  }

  // ----- Instrument thread side -----

  /**
   * @brief Takes the newest settings sent by the GUI, if any.
   * @param settings  Receives them when the function returns true.
   * @return True if new settings were copied into @p settings.
   */
  bool take_settings(instruments::scope_settings& settings);

  /// @brief Consumes a rearm request; true if there was one.
  bool take_rearm() noexcept;

  /// @brief Consumes an autoscale request; true if there was one.
  bool take_autoscale_request() noexcept;

  /// @brief Sends an autoscale proposal to the GUI.
  void publish_autoscale(const instruments::scope_settings& proposal);

  /**
   * @brief The frame slot the oscilloscope renders into.
   *
   * Rendering straight into the slot avoids copying the traces; when
   * render() returns false the slot is untouched and nothing is published.
   * @return The writer's slot of the frame buffer.
   */
  [[nodiscard]] instruments::scope_frame& frame_slot() noexcept {
    return frames_.write_buffer();
  }

  /// @brief Hands the frame rendered into frame_slot() to the GUI.
  void publish_frame() noexcept {
    frames_.publish();
  }

 private:
  triple_buffer<instruments::scope_settings> settings_;
  triple_buffer<instruments::scope_settings> proposal_;
  triple_buffer<instruments::scope_frame> frames_;
  std::atomic<bool> rearm_{false};
  std::atomic<bool> autoscale_{false};
};

}  // namespace app

#endif  // APP_SCOPE_LINK_H
