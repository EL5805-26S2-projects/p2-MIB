/* Ruta de procesamiento del canal B: captura A, filtro de red, ecualizador,
 * volumen, línea de retardo y captura B.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Armar la ruta en un solo lugar reutilizable por main.cpp y
 * por las pruebas, para que main solo cree y conecte (CON-5).
 */

/**
 * @file processing_route.h
 * @brief Builds the processing path observed by channels A and B.
 */

#ifndef APP_PROCESSING_ROUTE_H
#define APP_PROCESSING_ROUTE_H

#include <memory>

#include "acquisition/capture_taps.h"
#include "acquisition/frame_queue.h"
#include "core/audio_pipeline.h"
#include "dsp/delay_line.h"
#include "dsp/equalizer.h"
#include "dsp/hum_filter.h"
#include "dsp/volume.h"

namespace app {

/// @brief The stages of the path, kept so the GUI can control them.
struct processing_route {
  std::shared_ptr<acquisition::input_tap> tap_a;
  std::shared_ptr<dsp::hum_filter<float>> hum;
  std::shared_ptr<dsp::equalizer<float>> equalizer;
  std::shared_ptr<dsp::volume<float>> volume;
  std::shared_ptr<dsp::delay_line<float>> delay;
  std::shared_ptr<acquisition::output_tap> tap_b;
};

/**
 * @brief Adds the path to @p pipeline, in this order:
 *        tap A → hum → equalizer → volume → delay → tap B.
 *
 * DESIGN LORE: The hum filter goes first so that the equalizer (up to
 * +20 dB at 31.5 and 63 Hz) does not amplify the hum, and the echo of the
 * delay line does not recirculate it; this is the order of Project 1.
 * Channel A is the signal before the path and channel B after it (FR-1).
 *
 * @param pipeline  An empty pipeline, not yet prepared.
 * @param queue     Queue towards the instrument thread.
 * @return The stages, already added to @p pipeline.
 */
[[nodiscard]] processing_route build_processing_route(
    dsp::audio_pipeline<float>& pipeline,
    std::shared_ptr<acquisition::frame_queue> queue);

}  // namespace app

#endif  // APP_PROCESSING_ROUTE_H