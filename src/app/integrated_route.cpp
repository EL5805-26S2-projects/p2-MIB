/* Ensamble de etapas de la ruta del canal B con transiciones suavizadas.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: exponer los controles del canal B y mantener el orden P1.
 */

#include "app/integrated_route.h"

#include <utility>

namespace app {

integrated_route build_integrated_route(
    dsp::audio_pipeline<float>& pipeline,
    std::shared_ptr<acquisition::frame_queue> queue) {
  integrated_route route;
  route.tap_a = std::make_shared<acquisition::input_tap>();
  route.hum = std::make_shared<dsp::smoothed_hum_filter>();
  route.equalizer = std::make_shared<dsp::smoothed_equalizer>();
  route.volume = std::make_shared<dsp::smoothed_volume>();
  route.delay = std::make_shared<dsp::smoothed_delay>();
  route.tap_b =
      std::make_shared<acquisition::output_tap>(route.tap_a, std::move(queue));

  pipeline.add_stage(route.tap_a);
  pipeline.add_stage(route.hum);
  pipeline.add_stage(route.equalizer);
  pipeline.add_stage(route.volume);
  pipeline.add_stage(route.delay);
  pipeline.add_stage(route.tap_b);
  return route;
}

}  // namespace app
