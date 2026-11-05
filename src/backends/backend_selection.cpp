/**
 * @file backend_selection.cpp
 * @brief Command-line selection of the audio backend, and the query of
 *        its sampling rate.
 * @version v0.1.0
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

#include "backends/backend_selection.h"

#include <iostream>
#include <span>
#include <stdexcept>

#ifdef HAVE_JACK
#include "backends/jack_backend.h"
#endif
#ifdef HAVE_PIPEWIRE
#include "backends/pipewire_backend.h"
#endif
#ifdef HAVE_ALSA
#include "backends/alsa_backend.h"
#endif

namespace po = boost::program_options;

namespace dsp {

void add_backend_options(po::options_description& desc) {
  // clang-format off
  desc.add_options()
    ("jack,j", "Use the JACK backend (requires jackd running via qjackctl).")
    ("pipewire,p", "Use the native PipeWire backend.")
    ("alsa,a",
      "Use the ALSA backend (direct hardware access, no server needed).")
    ("device,d", po::value<std::string>()->default_value("default"),
      "ALSA device name (ignored when using JACK).");
  // clang-format on
}

int backend_flags_given(const po::variables_map& vm) {
  return static_cast<int>(vm.count("jack") + vm.count("pipewire") +
                          vm.count("alsa"));
}

std::unique_ptr<audio_backend> make_backend(const po::variables_map& vm,
                                            std::string& name) {
  if (backend_flags_given(vm) != 1) {
    throw std::runtime_error(
        "Specify exactly one backend (--jack, --pipewire, or --alsa).");
  }
  if (vm.count("jack")) {
#ifdef HAVE_JACK
    std::cout << "I> Initialising JACK backend.\n"
              << "   Tip: if audio is choppy, try: pw-jack with this "
                 "program and --jack\n";
    name = "JACK";
    return std::make_unique<jack_backend>();
#else
    throw std::runtime_error(
        "This build was compiled without JACK support.  Install "
        "libjack-jackd2-dev and rebuild.");
#endif
  }
  if (vm.count("pipewire")) {
#ifdef HAVE_PIPEWIRE
    std::cout << "I> Initialising PipeWire backend.\n";
    name = "PipeWire";
    return std::make_unique<pipewire_backend>();
#else
    throw std::runtime_error(
        "This build was compiled without PipeWire support.  Install "
        "libpipewire-0.3-dev and rebuild.");
#endif
  }
#ifdef HAVE_ALSA
  const std::string device = vm["device"].as<std::string>();
  std::cout << "I> Initialising ALSA backend on device: " << device << "\n";
  name = "ALSA";
  return std::make_unique<alsa_backend>(device);
#else
  throw std::runtime_error(
      "This build was compiled without ALSA support.  Install "
      "libasound2-dev and rebuild.");
#endif
}

std::size_t query_sample_rate(audio_backend& backend,
                              std::string_view client_name) {
  const bool ok = backend.initialize(
      client_name, [](std::span<const float>, std::span<float> out) {
        for (float& v : out) {
          v = 0.0f;
        }
      });
  const std::size_t rate = backend.sample_rate();
  backend.stop();
  if (!ok || rate == 0) {
    throw std::runtime_error(
        "The audio backend could not be initialised to read its sampling "
        "rate; is the audio server running?");
  }
  return rate;
}

}  // namespace dsp
