/* Constructor de la ruta activa del canal B para la interfaz integrada.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: instalar los adaptadores suavizados sin lógica de ruta en main.
 */

#ifndef APP_INTEGRATED_ROUTE_H
#define APP_INTEGRATED_ROUTE_H

#include <memory>

#include "acquisition/capture_taps.h"
#include "acquisition/frame_queue.h"
#include "core/audio_pipeline.h"
#include "dsp/smoothed_delay.h"
#include "dsp/smoothed_equalizer.h"
#include "dsp/smoothed_hum_filter.h"
#include "dsp/smoothed_volume.h"

namespace app {

struct integrated_route {
  std::shared_ptr<acquisition::input_tap> tap_a;
  std::shared_ptr<dsp::smoothed_hum_filter> hum;
  std::shared_ptr<dsp::smoothed_equalizer> equalizer;
  std::shared_ptr<dsp::smoothed_volume> volume;
  std::shared_ptr<dsp::smoothed_delay> delay;
  std::shared_ptr<acquisition::output_tap> tap_b;
};

[[nodiscard]] integrated_route build_integrated_route(
    dsp::audio_pipeline<float>& pipeline,
    std::shared_ptr<acquisition::frame_queue> queue);

}  // namespace app

#endif  // APP_INTEGRATED_ROUTE_H
