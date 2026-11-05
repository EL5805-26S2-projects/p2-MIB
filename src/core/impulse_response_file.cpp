/**
 * @file impulse_response_file.cpp
 * @brief Reading and writing impulse response files with libsndfile.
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

#include "core/impulse_response_file.h"

#include <sndfile.h>

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>

namespace dsp {

namespace {

/// Closes a libsndfile handle when it goes out of scope.
struct sndfile_closer {
  void operator()(SNDFILE* file) const noexcept {
    sf_close(file);
  }
};

[[noreturn]] void fail(const std::filesystem::path& path,
                       const std::string& reason) {
  throw std::runtime_error(path.string() + ": " + reason);
}

}  // namespace

impulse_response read_impulse_response(const std::filesystem::path& path) {
  SF_INFO info{};
  const std::unique_ptr<SNDFILE, sndfile_closer> file(
      sf_open(path.c_str(), SFM_READ, &info));
  if (!file) {
    fail(path, sf_strerror(nullptr));
  }
  if (info.channels != 1) {
    fail(path, "an impulse response must be mono, but the file has " +
                   std::to_string(info.channels) + " channels");
  }
  if (info.frames <= 0) {
    fail(path, "the file has no samples");
  }

  impulse_response ir;
  ir.sample_rate = static_cast<std::size_t>(info.samplerate);
  ir.samples.resize(static_cast<std::size_t>(info.frames));
  if (sf_readf_float(file.get(), ir.samples.data(), info.frames) !=
      info.frames) {
    fail(path, "the file is truncated");
  }
  return ir;
}

void write_impulse_response(const std::filesystem::path& path,
                            const impulse_response& ir) {
  if (ir.samples.empty()) {
    throw std::invalid_argument(path.string() +
                                ": an impulse response needs samples");
  }
  if (ir.sample_rate == 0) {
    throw std::invalid_argument(path.string() +
                                ": an impulse response needs a sample rate");
  }

  SF_INFO info{};
  info.samplerate = static_cast<int>(ir.sample_rate);
  info.channels = 1;
  info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
  std::unique_ptr<SNDFILE, sndfile_closer> file(
      sf_open(path.c_str(), SFM_WRITE, &info));
  if (!file) {
    fail(path, sf_strerror(nullptr));
  }
  const auto frames = static_cast<sf_count_t>(ir.samples.size());
  const bool written =
      sf_writef_float(file.get(), ir.samples.data(), frames) == frames;
  file.reset();
  if (!written) {
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    fail(path, "writing the file failed");
  }
}

}  // namespace dsp
