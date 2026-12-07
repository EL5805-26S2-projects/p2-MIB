/* Enlace del osciloscopio entre la GUI y el hilo de los instrumentos:
 * configuración y órdenes de la GUI hacia el osciloscopio, y cuadros y
 * propuestas de autoescala de vuelta, sin mutex.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Los instrumentos son síncronos y solo los toca su hilo
 * (CON-3); la GUI no puede llamarlos directamente, así que se comunica con
 * ese hilo por búferes triples y banderas atómicas (M1-07, M1-08).
 *
 * Modificación: scope_link deriva de app::instrument_link y solo agrega la
 * autoescala; los ajustes, el rearme y los cuadros vienen de la plantilla.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: instrument_link nació como generalización de este enlace
 * (#27); mantener las dos copias era duplicación de código.
 */

/**
 * @file scope_link.h
 * @brief Lock-free channel between the GUI and the oscilloscope's thread.
 */

#ifndef APP_SCOPE_LINK_H
#define APP_SCOPE_LINK_H

#include <atomic>

#include "app/instrument_link.h"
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
 * Settings, rearm and frames are exactly those of every instrument, so
 * they come from app::instrument_link; this class only adds the two
 * arrows of the autoscale (the request flag and the proposal buffer).
 *
 * Owned through std::shared_ptr by main.cpp, the worker and the window.
 */
class scope_link : public instrument_link<instruments::scope_settings,
                                          instruments::scope_frame> {
 public:
  // ----- GUI side (settings, rearm and frames: see instrument_link) -----

  /// @brief Asks the oscilloscope for an autoscale proposal.
  void request_autoscale() noexcept;

  /**
   * @brief Picks up the autoscale proposal, if one arrived.
   * @param proposal  Receives it when the function returns true.
   * @return True if a new proposal was copied into @p proposal.
   */
  bool take_autoscale(instruments::scope_settings& proposal);

  // ----- Instrument thread side -----

  /// @brief Consumes an autoscale request; true if there was one.
  bool take_autoscale_request() noexcept;

  /// @brief Sends an autoscale proposal to the GUI.
  void publish_autoscale(const instruments::scope_settings& proposal);

 private:
  triple_buffer<instruments::scope_settings> proposal_;  ///< To the GUI.
  std::atomic<bool> autoscale_{false};  ///< Autoscale requested.
};

}  // namespace app

#endif  // APP_SCOPE_LINK_H
