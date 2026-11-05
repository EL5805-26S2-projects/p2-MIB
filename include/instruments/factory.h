/**
 * @file factory.h
 * @brief Creation of the instruments the application and the
 *        evaluation harness use.
 * @version v0.2.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 *
 * 3. Neither the name of the authors nor the names of its contributors
 *    may be used to endorse or promote products derived from this
 *    software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef INSTRUMENTS_FACTORY_H
#define INSTRUMENTS_FACTORY_H

#include <memory>

#include "instruments/oscilloscope.h"
#include "instruments/spectrogram.h"
#include "instruments/spectrum_analyzer.h"

namespace instruments {

/**
 * @brief Creates the oscilloscope of the application.
 *
 * DESIGN LORE: The evaluation harness creates the instruments only
 * through these three functions, so they must return the group's own
 * classes; the provisional ones are there only so that everything
 * compiles from the start.
 */
[[nodiscard]] std::unique_ptr<oscilloscope> make_oscilloscope();

/// @brief Creates the spectrum analyzer of the application.
[[nodiscard]] std::unique_ptr<spectrum_analyzer> make_spectrum_analyzer();

/// @brief Creates the spectrogram of the application.
[[nodiscard]] std::unique_ptr<spectrogram> make_spectrogram();

}  // namespace instruments

#endif  // INSTRUMENTS_FACTORY_H
