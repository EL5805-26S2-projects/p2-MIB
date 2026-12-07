/* Ruta de procesamiento del canal B: captura A, filtro de red, ecualizador,
 * volumen, línea de retardo y captura B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Armar la ruta en un solo lugar reutilizable por main.cpp y
 * por las pruebas, para que main solo cree y conecte (CON-5).
 */

/**
 * @file processing_route.cpp
 * @brief Implementation of the processing path builder.
 */

#include "app/processing_route.h"

#include <utility>

namespace app {

processing_route build_processing_route(
    dsp::audio_pipeline<float>& pipeline,
    std::shared_ptr<acquisition::frame_queue> queue) {
  processing_route route;
  route.tap_a = std::make_shared<acquisition::input_tap>();
  route.hum = std::make_shared<dsp::hum_filter<float>>();
  route.equalizer = std::make_shared<dsp::equalizer<float>>();
  route.volume = std::make_shared<dsp::volume<float>>();
  route.delay = std::make_shared<dsp::delay_line<float>>();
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