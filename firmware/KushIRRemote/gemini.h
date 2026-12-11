#pragma once
#include <Arduino.h>

struct VoiceCmd {
  String transcript;
  String device = "NONE";   // AC | TV | STB | NONE
  String action = "UNKNOWN";
  String mode   = "NONE";    // COOL HEAT DRY FAN AUTO
  String fan    = "NONE";    // AUTO LOW MED HIGH
  int value     = -1;        // temperature, step, or repeat count
};

enum GeminiStatus { G_OK, G_NO_KEY, G_AUTH, G_NET, G_HTTP, G_PARSE };

// Streams the WAV to Gemini as base64 in 3 KB chunks (no big RAM spike), with model failover.
GeminiStatus geminiInterpret(const uint8_t* wav, size_t wavLen, VoiceCmd& out, String& err);
