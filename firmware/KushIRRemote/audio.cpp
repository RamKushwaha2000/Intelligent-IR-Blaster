#include "audio.h"
#include "config.h"
#include <driver/i2s.h>
#include <math.h>

// Heap-allocated WAV buffer: 44-byte header + 16-bit PCM (96 KB for 3 s @ 16 kHz).
static uint8_t* wavBuf = nullptr;

const uint8_t* audioWav() { return wavBuf; }

static void put32(uint8_t* p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put16(uint8_t* p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

static void writeHeader(uint32_t dataBytes) {
  memcpy(wavBuf + 0, "RIFF", 4);  put32(wavBuf + 4, 36 + dataBytes);
  memcpy(wavBuf + 8, "WAVEfmt ", 8);
  put32(wavBuf + 16, 16);  put16(wavBuf + 20, 1);  put16(wavBuf + 22, 1);
  put32(wavBuf + 24, AUDIO_SAMPLE_RATE);  put32(wavBuf + 28, AUDIO_SAMPLE_RATE * 2);
  put16(wavBuf + 32, 2);  put16(wavBuf + 34, 16);
  memcpy(wavBuf + 36, "data", 4);  put32(wavBuf + 40, dataBytes);
}

size_t audioRecord(void (*levelCb)(uint8_t)) {
  if (!wavBuf) {
    wavBuf = (uint8_t*)malloc(WAV_HEADER_SIZE + AUDIO_MAX_SAMPLES * 2);
    if (!wavBuf) { Serial.println("[AUD] heap alloc failed"); return 0; }
  }

  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = AUDIO_SAMPLE_RATE;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;      // INMP441: 24-bit data in 32-bit slot
  c.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;       // L/R pin tied to GND = left channel
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  c.dma_buf_count = 6;
  c.dma_buf_len = 256;
  c.use_apll = false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = PIN_I2S_SCK;
  pins.ws_io_num = PIN_I2S_WS;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = PIN_I2S_SD;

  if (i2s_driver_install(I2S_NUM_0, &c, 0, NULL) != ESP_OK) { Serial.println("[AUD] i2s install failed"); return 0; }
  if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) { i2s_driver_uninstall(I2S_NUM_0); return 0; }

  int16_t* pcm = (int16_t*)(wavBuf + WAV_HEADER_SIZE);
  static int32_t raw[256];
  size_t n = 0, discard = 1600;           // drop first 100 ms: mic start-up + DC settle
  bool first = true, speech = false;
  float xp = 0, yp = 0, noise = 0, thr = AUDIO_VAD_MIN_THRESHOLD;
  int noiseChunks = 0;
  uint32_t speechChunks = 0, silentChunks = 0;
  uint32_t t0 = millis();

  while (n < AUDIO_MAX_SAMPLES) {
    size_t br = 0;
    esp_err_t e = i2s_read(I2S_NUM_0, raw, sizeof(raw), &br, pdMS_TO_TICKS(100));
    if (e != ESP_OK || br == 0) { if (millis() - t0 > 5000) break; continue; }
    size_t cnt = br / 4, used = 0;
    double sumsq = 0;
    for (size_t i = 0; i < cnt; i++) {
      if (discard) { discard--; continue; }
      float x = (float)(raw[i] >> AUDIO_GAIN_SHIFT);
      if (first) { xp = x; first = false; }
      float y = x - xp + 0.995f * yp;      // one-pole DC-blocking high-pass
      xp = x; yp = y;
      int32_t s = (int32_t)y;
      if (s > 32767) s = 32767; else if (s < -32768) s = -32768;
      if (n < AUDIO_MAX_SAMPLES) { pcm[n++] = (int16_t)s; sumsq += (double)s * s; used++; }
    }
    if (!used) continue;
    float rms = sqrtf((float)(sumsq / used));
    if (levelCb) levelCb((uint8_t)min(100.0f, rms / 40.0f));

    if (noiseChunks < 10) {                // calibrate noise floor on first ~160 ms
      noise += rms;
      if (++noiseChunks == 10) { noise /= 10; thr = max(noise * 3.0f, (float)AUDIO_VAD_MIN_THRESHOLD); }
      continue;
    }
    if (rms > thr) { speechChunks++; silentChunks = 0; if (speechChunks >= 2) speech = true; }
    else if (speech) silentChunks++;
    else speechChunks = 0;

    uint32_t silentMs = silentChunks * 256UL * 1000UL / AUDIO_SAMPLE_RATE;
    if (speech && silentMs >= AUDIO_END_SILENCE_MS && n > AUDIO_SAMPLE_RATE / 2) break;
  }
  i2s_driver_uninstall(I2S_NUM_0);

  Serial.printf("[AUD] samples=%u speech=%d thr=%.0f\n", (unsigned)n, speech, thr);
  if (!speech || n < AUDIO_SAMPLE_RATE / 4) return 0;
  writeHeader((uint32_t)n * 2);
  return WAV_HEADER_SIZE + n * 2;
}
