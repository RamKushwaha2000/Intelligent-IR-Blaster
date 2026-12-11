#pragma once
#include <Arduino.h>

#define FW_VERSION          "1.0.0"
#define DEVICE_NAME_PREFIX  "Kush-IR-"

// ---------------- Pins (ESP32 38-pin DevKit, ESP32-D0WD-V3) ----------------
#define PIN_IR_TX      4    // -> 100R -> AO3400A gate (10k pull-down on gate)
#define PIN_I2S_WS     25   // INMP441 WS
#define PIN_I2S_SCK    26   // INMP441 SCK / BCLK
#define PIN_I2S_SD     33   // INMP441 SD (data out of mic)
#define PIN_OLED_SDA   21
#define PIN_OLED_SCL   22
#define OLED_ADDR      0x3C
#define PIN_BUTTON     0    // BOOT button (active LOW, external pull-up on board)

// ---------------- Behaviour ----------------
#define LONG_PRESS_MS          3000UL
#define WIFI_CONNECT_TIMEOUT_MS 20000UL
#define PROVISION_TIMEOUT_MS   (10UL * 60UL * 1000UL)

// ---------------- Audio ----------------
#define AUDIO_SAMPLE_RATE      16000
#define AUDIO_MAX_SECONDS      3       // 3 s => 96 KB static buffer (no PSRAM needed)
#define AUDIO_MAX_SAMPLES      ((size_t)AUDIO_SAMPLE_RATE * AUDIO_MAX_SECONDS)
#define WAV_HEADER_SIZE        44
#define AUDIO_GAIN_SHIFT       13      // INMP441 is 24-bit in a 32-bit slot. >>16 = unity, >>13 = 8x gain
#define AUDIO_VAD_MIN_THRESHOLD 250    // minimum RMS threshold for "speech"
#define AUDIO_END_SILENCE_MS   700     // stop recording this long after speech ends

// ---------------- Gemini ----------------
#define GEMINI_HOST            "generativelanguage.googleapis.com"
#define GEMINI_PORT            443
#define GEMINI_B64_CHUNK_RAW   3072    // multiple of 3 -> 4096 base64 chars per TLS write
// Tried in order. Fails over on 400/404/429/5xx. Check ai.google.dev for current model names.
static const char* const GEMINI_MODELS[] = {
  "gemini-2.5-flash",
  "gemini-2.5-flash-lite",
  "gemini-flash-latest"
};
#define GEMINI_MODEL_COUNT (sizeof(GEMINI_MODELS) / sizeof(GEMINI_MODELS[0]))

// TLS: by default the certificate is NOT verified (setInsecure) to save flash/heap and avoid
// root-CA expiry bricking. To verify, define GEMINI_ROOT_CA as a PEM string (GTS Root R1/R4).
// #define GEMINI_ROOT_CA "-----BEGIN CERTIFICATE-----\n...\n-----END CERTIFICATE-----\n"

// ---------------- IR ----------------
// Optional sub-model for IRac protocols that have one (-1 = library default).
// Voltas 122LZF remotes: set to 1.
#define AC_REMOTE_MODEL        (-1)
