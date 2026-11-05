/**
 * @file impulse_response_file.h
 * @brief Reading and writing impulse responses (FIR coefficients) as
 *        audio files.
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

#ifndef IMPULSE_RESPONSE_FILE_H
#define IMPULSE_RESPONSE_FILE_H

#include <cstddef>
#include <filesystem>
#include <vector>

namespace dsp {

/**
 * @brief An impulse response together with its sampling frequency.
 */
struct impulse_response {
  std::vector<float> samples;  ///< h[0], h[1], ... in time order.
  std::size_t sample_rate{0};  ///< Sampling frequency in Hz.
};

/**
 * @brief Reads a mono impulse response from an audio file.
 *
 * Any format libsndfile reads is accepted.  The exchange format of this
 * homework is 32-bit float WAV, whose samples are returned exactly as
 * stored, also outside [-1, 1]; integer formats are scaled to [-1, 1).
 *
 * DESIGN LORE: Impulse responses travel as 32-bit float WAV because the
 * sample rate travels with the data and Python (soundfile, scipy) and
 * Octave (audioread) read it natively.  The file is mono because a FIR
 * has one channel; a stereo file is rejected instead of silently mixed,
 * since mixing two responses would yield a third one nobody measured.
 *
 * Call it outside the real-time thread: it reads the whole file and
 * allocates memory.
 *
 * @param path  File to read.
 * @return The samples of the file and its sampling frequency.
 * @throws std::runtime_error if the file cannot be read, is not mono or
 *         has no samples.  The message names the file.
 */
[[nodiscard]] impulse_response read_impulse_response(
    const std::filesystem::path& path);

/**
 * @brief Writes @p ir as a 32-bit float mono WAV file, the exchange format
 *        of this homework (see read_impulse_response()).
 *
 * An existing file is replaced.  Call it outside the real-time thread.
 *
 * @throws std::invalid_argument if @p ir has no samples or no rate.
 * @throws std::runtime_error if the file cannot be written; then no
 *         partial file is left behind.  The message names the file.
 */
void write_impulse_response(const std::filesystem::path& path,
                            const impulse_response& ir);

}  // namespace dsp

#endif  // IMPULSE_RESPONSE_FILE_H
