/**
 * @file alsa_transfer.h
 * @brief Transfer of one whole block through an ALSA PCM, with
 *        recovery from xruns.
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

#ifndef ALSA_TRANSFER_H
#define ALSA_TRANSFER_H

#include <cerrno>
#include <cstddef>

namespace dsp {

/// Outcome of transfer_block().
struct transfer_result {
  bool ok{true};         ///< Every frame was transferred.
  long error{0};         ///< The negative errno that stopped it, if not.
  std::size_t xruns{0};  ///< Overruns or underruns recovered on the way.
};

/// Recoveries or retries one block may need before it counts as failed.
inline constexpr int ALSA_MAX_RETRIES = 4;

/**
 * @brief Transfers @p frames frames with @p io, which may transfer fewer
 *        than asked, recovering from xruns with @p recover.
 *
 * @p io(offset, count) transfers up to @p count frames starting at frame
 * @p offset of the block and returns what snd_pcm_readi()/writei() do:
 * the frames transferred, or a negative errno.  @p recover(err) is
 * snd_pcm_recover() on the same PCM and returns a negative errno if it
 * cannot recover.
 *
 * -EPIPE (xrun) and -ESTRPIPE (suspend) are recovered and the transfer
 * continues; -EINTR, -EAGAIN and zero frames are retried; anything else
 * (-ENODEV when a USB card is unplugged, -EBADFD, ...) is fatal.
 *
 * DESIGN LORE: The backend ignored these results.  After a single xrun
 * (a filter that overran once) the PCM stayed in the XRUN state, every
 * later call returned -EPIPE at once, and the loop spun processing stale
 * input with nothing played and is_alive() still true: the audio stopped
 * forever without a message.  The logic is a template over the two
 * calls so that the tests can drive it without a sound card.
 */
template <typename Io, typename Recover>
[[nodiscard]] transfer_result transfer_block(std::size_t frames, Io&& io,
                                             Recover&& recover) {
  transfer_result result;
  std::size_t done = 0;
  int retries = 0;
  while (done < frames) {
    const long n = io(done, frames - done);
    if (n > 0) {
      done += static_cast<std::size_t>(n);
      continue;
    }
    if (++retries > ALSA_MAX_RETRIES) {
      result.ok = false;
      result.error = n < 0 ? n : -EIO;
      return result;
    }
    if (n == -EPIPE || n == -ESTRPIPE) {
      ++result.xruns;
      const int err = recover(static_cast<int>(n));
      if (err < 0) {
        result.ok = false;
        result.error = err;
        return result;
      }
    } else if (n != 0 && n != -EINTR && n != -EAGAIN) {
      result.ok = false;
      result.error = n;
      return result;
    }
  }
  return result;
}

}  // namespace dsp

#endif  // ALSA_TRANSFER_H
