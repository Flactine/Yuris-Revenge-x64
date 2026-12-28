// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class FileClass;

struct AudioOggStream;
bool AudioOggAvailable() noexcept;

// Opens an Ogg Vorbis stream at the start of an already opened file.
// frames is the number of decoded PCM frames; PCM output is interleaved 16-bit.
AudioOggStream * AudioOggOpen(FileClass * file, int * rate, int * channels, long long * frames);
// Decodes up to bytes of PCM. Returns the bytes written, 0 at the end, or -1 on failure.
int AudioOggRead(AudioOggStream * stream, void * pcm, int bytes);
void AudioOggClose(AudioOggStream * stream);
