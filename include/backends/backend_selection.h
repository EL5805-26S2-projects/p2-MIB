/**
 * @file backend_selection.h
 * @brief Command-line selection of the audio backend, and the query of
 *        its sampling rate, used by pds_spec and the tests.
 * @version v0.1.1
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

#ifndef BACKEND_SELECTION_H
#define BACKEND_SELECTION_H

#include <boost/program_options.hpp>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "backends/audio_backend.h"

namespace dsp {

/// @brief Adds --jack, --pipewire, --alsa and --device to @p desc.
void add_backend_options(boost::program_options::options_description& desc);

/// @brief How many of --jack, --pipewire and --alsa were given.
[[nodiscard]] int backend_flags_given(
    const boost::program_options::variables_map& vm);

/**
 * @brief Constructs the backend that the flags of @p vm select, and
 *        stores its display name in @p name.
 * @throws std::runtime_error unless exactly one backend flag was given,
 *         or if that backend was not compiled in.
 */
[[nodiscard]] std::unique_ptr<audio_backend> make_backend(
    const boost::program_options::variables_map& vm, std::string& name);

/**
 * @brief The sampling rate at which @p backend delivers audio: it is
 *        initialized with a silent callback, asked, and stopped.
 *
 * DESIGN LORE: The audio backend is the single source of truth of the
 * sampling rate.  A tool that writes files for the audio server (in
 * Homework 3, the pds_sysid stimulus) asks it here first, so that every
 * file is at the rate the server runs at, and nobody resamples
 * anything.  JACK reports the rate of its server; ALSA and PipeWire
 * report the rate this program requests, and the system converts behind
 * them.
 *
 * @throws std::runtime_error if the backend cannot be initialized.
 */
[[nodiscard]] std::size_t query_sample_rate(audio_backend& backend,
                                            std::string_view client_name);

}  // namespace dsp

#endif  // BACKEND_SELECTION_H
