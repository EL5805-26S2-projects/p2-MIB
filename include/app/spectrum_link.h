/* Enlace entre la GUI y el analizador de espectro.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06): el analizador usa el enlace genérico
 * app::instrument_link con sus propios ajustes y cuadros.
 */

/**
 * @file spectrum_link.h
 * @brief Link between the GUI and the spectrum analyzer.
 */

#ifndef APP_SPECTRUM_LINK_H
#define APP_SPECTRUM_LINK_H

#include "app/instrument_link.h"
#include "instruments/spectrum_analyzer.h"

namespace app {

/// @brief Settings to the analyzer, frames back to the GUI (see
///        app::instrument_link).
using spectrum_link = instrument_link<instruments::spectrum_settings,
                                      instruments::spectrum_frame>;

}  // namespace app

#endif  // APP_SPECTRUM_LINK_H
