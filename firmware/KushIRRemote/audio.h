#pragma once
#include <Arduino.h>

// Records one utterance (tap-to-talk, auto-stops after speech + silence or AUDIO_MAX_SECONDS).
// Returns total WAV size in bytes (header + PCM), or 0 if no speech / driver error.
size_t audioRecord(void (*levelCb)(uint8_t pct));
const uint8_t* audioWav();
