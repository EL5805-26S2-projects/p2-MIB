/* Enlace genérico entre el hilo de la GUI y el hilo de los instrumentos:
 * ajustes hacia el instrumento, cuadros hacia la GUI y la orden de rearmar,
 * sin mutex.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), decisión 1: el analizador necesita el mismo
 * enlace que app::scope_link del osciloscopio (M1); una plantilla evita
 * duplicarlo para el analizador y el espectrograma (DRY). scope_link queda
 * como está; Isaac lo eligió a partir de alternativas presentadas.
 *
 * Modificación: app::scope_link pasa a derivar de esta plantilla.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: completar la generalización y quitar la duplicación con el
 * enlace del osciloscopio.
 */

/**
 * @file instrument_link.h
 * @brief Settings, frames and rearm between the GUI and an instrument.
 */

#ifndef APP_INSTRUMENT_LINK_H
#define APP_INSTRUMENT_LINK_H

#include <atomic>

#include "app/triple_buffer.h"

namespace app {

/**
 * @class instrument_link
 * @brief Everything that travels between the GUI thread and the
 *        instrument thread for one instrument.
 *
 * @details
 * Instruments may only be called from the instrument thread
 * (app::instrument_worker): their interfaces are synchronous and not
 * thread safe.  The GUI leaves requests here and picks up frames from
 * here, never calling the instrument.
 * @verbatim
 *   GUI thread                                  instrument thread
 *   ----------                                  -----------------
 *   request_settings(s) --[settings_ buffer]--> take_settings() -> configure()
 *   request_rearm()     --[rearm_ flag]-------> take_rearm()    -> rearm()
 *   update_frame(),     <--[frames_ buffer]---- render(frame_slot())
 *   frame()                                        -> publish_frame()
 * @endverbatim
 * Values go through app::triple_buffer (newest wins, one atomic exchange);
 * the rearm order is an atomic flag set with store(true) and consumed with
 * exchange(false), so it runs exactly once.  No mutex and no waiting on
 * either side.
 *
 * DESIGN LORE: Born as the generalization of app::scope_link (M1) for
 * the analyzer.  scope_link now derives from this template and only adds
 * the oscilloscope's autoscale, so the three instruments share one link.
 *
 * @tparam Settings  The instrument's settings; copy-assignable.
 * @tparam Frame     The instrument's frame; copy-assignable.
 */
template <typename Settings, typename Frame>
class instrument_link {
 public:
  // ----- GUI side -----

  /// @brief Sends new settings; only the newest matters.
  void request_settings(const Settings& settings) {
    settings_.write(settings);
  }

  /// @brief Asks the instrument to rearm single mode.
  void request_rearm() noexcept {
    rearm_.store(true, std::memory_order_release);
  }

  /// @brief Takes the newest frame published, if any.
  /// @return True if frame() now holds a frame not seen before.
  bool update_frame() noexcept {
    return frames_.update();
  }

  /// @brief The frame taken by the last update_frame() (GUI thread only).
  [[nodiscard]] const Frame& frame() const noexcept {
    return frames_.read_buffer();
  }

  // ----- instrument side -----

  /**
   * @brief Copies the newest settings into @p settings, if new ones
   *        arrived.
   * @return True if @p settings was updated.
   */
  bool take_settings(Settings& settings) {
    if (!settings_.update()) {
      return false;
    }
    settings = settings_.read_buffer();
    return true;
  }

  /// @brief Consumes the rearm order; true if there was one.
  bool take_rearm() noexcept {
    return rearm_.exchange(false, std::memory_order_acquire);
  }

  /// @brief The slot render() fills before publish_frame().
  [[nodiscard]] Frame& frame_slot() noexcept {
    return frames_.write_buffer();
  }

  /// @brief Hands the filled slot to the GUI.
  void publish_frame() noexcept {
    frames_.publish();
  }

 private:
  triple_buffer<Settings> settings_;
  triple_buffer<Frame> frames_;
  std::atomic<bool> rearm_{false};
};

}  // namespace app

#endif  // APP_INSTRUMENT_LINK_H
