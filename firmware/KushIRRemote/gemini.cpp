#include "gemini.h"
#include "config.h"
#include "storage.h"
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "mbedtls/base64.h"

static const char SYS_PROMPT[] =
  "You are the brain of a home IR remote control. The speaker uses English, Hindi or Hinglish. "
  "Put a short romanized transcript in transcript. "
  "Devices: AC (air conditioner, split, cooler), TV (television), STB (set-top box, DTH, cable box). "
  "Actions: POWER_ON, POWER_OFF, POWER_TOGGLE, SET_TEMP (AC, value is degrees Celsius 16 to 30, implies power on), "
  "TEMP_UP, TEMP_DOWN (value is the step, default 1), SET_MODE (AC, set mode), SET_FAN (AC, set fan), "
  "VOL_UP, VOL_DOWN, MUTE, CH_UP, CH_DOWN (value is the repeat count, default 1), "
  "SCAN (user wants to find or pair the right remote protocol for that device). "
  "Examples: 'AC 24 pe kar do' = AC SET_TEMP 24. 'AC band karo' = AC POWER_OFF. 'thoda thanda' = AC TEMP_DOWN. "
  "'turn off the TV' = TV POWER_OFF. 'set-top box mute' = STB MUTE. 'volume 5 badha do' = TV VOL_UP 5. "
  "'AC ko cool mode me karo' = AC SET_MODE COOL. 'fan tez' = AC SET_FAN HIGH. "
  "If the request is unclear or unrelated use device NONE and action UNKNOWN.";

static const char SCHEMA[] =
  "{\"type\":\"OBJECT\",\"properties\":{"
  "\"transcript\":{\"type\":\"STRING\"},"
  "\"device\":{\"type\":\"STRING\",\"enum\":[\"AC\",\"TV\",\"STB\",\"NONE\"]},"
  "\"action\":{\"type\":\"STRING\",\"enum\":[\"POWER_ON\",\"POWER_OFF\",\"POWER_TOGGLE\",\"SET_TEMP\",\"TEMP_UP\",\"TEMP_DOWN\","
  "\"SET_MODE\",\"SET_FAN\",\"VOL_UP\",\"VOL_DOWN\",\"MUTE\",\"CH_UP\",\"CH_DOWN\",\"SCAN\",\"UNKNOWN\"]},"
  "\"value\":{\"type\":\"INTEGER\"},"
  "\"mode\":{\"type\":\"STRING\",\"enum\":[\"COOL\",\"HEAT\",\"DRY\",\"FAN\",\"AUTO\",\"NONE\"]},"
  "\"fan\":{\"type\":\"STRING\",\"enum\":[\"AUTO\",\"LOW\",\"MED\",\"HIGH\",\"NONE\"]}"
  "},\"required\":[\"transcript\",\"device\",\"action\"]}";

static uint8_t b64buf[4 * (GEMINI_B64_CHUNK_RAW / 3) + 8];

static bool writeAll(WiFiClientSecure& c, const uint8_t* p, size_t n) {
  uint32_t t = millis();
  while (n) {
    size_t w = c.write(p, n);
    if (w == 0) { if (!c.connected() || millis() - t > 15000) return false; delay(5); continue; }
    p += w; n -= w; t = millis();
  }
  return true;
}

// Returns HTTP status (>0) or -1 on network failure.
static int tryModel(const char* model, const uint8_t* wav, size_t wavLen, String& body) {
  WiFiClientSecure client;
#ifdef GEMINI_ROOT_CA
  client.setCACert(GEMINI_ROOT_CA);
#else
  client.setInsecure();
#endif
  client.setTimeout(20);
  if (!client.connect(GEMINI_HOST, GEMINI_PORT)) { Serial.println("[GEM] TLS connect failed"); return -1; }

  String pre = String("{\"systemInstruction\":{\"parts\":[{\"text\":\"") + SYS_PROMPT +
               " The speaker mostly uses " + cfg.lang + ".\"}]},\"contents\":[{\"role\":\"user\",\"parts\":["
               "{\"text\":\"Interpret this voice command.\"},{\"inlineData\":{\"mimeType\":\"audio/wav\",\"data\":\"";
  String suf = String("\"}}]}],\"generationConfig\":{\"temperature\":0,\"responseMimeType\":\"application/json\","
               "\"thinkingConfig\":{\"thinkingBudget\":0},\"responseSchema\":") + SCHEMA + "}}";

  size_t b64Len = 4 * ((wavLen + 2) / 3);
  size_t total = pre.length() + b64Len + suf.length();

  String hdr = String("POST /v1beta/models/") + model + ":generateContent HTTP/1.1\r\nHost: " GEMINI_HOST
               "\r\nx-goog-api-key: " + cfg.apiKey +
               "\r\nContent-Type: application/json\r\nContent-Length: " + String((unsigned)total) +
               "\r\nConnection: close\r\n\r\n";
  if (!writeAll(client, (const uint8_t*)hdr.c_str(), hdr.length()) ||
      !writeAll(client, (const uint8_t*)pre.c_str(), pre.length())) return -1;

  for (size_t i = 0; i < wavLen; i += GEMINI_B64_CHUNK_RAW) {
    size_t n = min((size_t)GEMINI_B64_CHUNK_RAW, wavLen - i), olen = 0;
    if (mbedtls_base64_encode(b64buf, sizeof(b64buf), &olen, wav + i, n) != 0) return -1;
    if (!writeAll(client, b64buf, olen)) { Serial.println("[GEM] write failed"); return -1; }
  }
  if (!writeAll(client, (const uint8_t*)suf.c_str(), suf.length())) return -1;

  uint32_t deadline = millis() + 30000;
  while (!client.available() && client.connected() && millis() < deadline) delay(10);
  String line = client.readStringUntil('\n');
  if (!line.startsWith("HTTP/")) return -1;
  int status = line.substring(9, 12).toInt();

  bool chunked = false;
  while (millis() < deadline) {
    line = client.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) break;
    line.toLowerCase();
    if (line.startsWith("transfer-encoding:") && line.indexOf("chunked") > 0) chunked = true;
  }

  body = "";
  body.reserve(1500);
  if (chunked) {
    while (millis() < deadline) {
      String sz = client.readStringUntil('\n');
      sz.trim();
      if (sz.length() == 0) { if (!client.connected() && !client.available()) break; continue; }
      long n = strtol(sz.c_str(), nullptr, 16);
      if (n <= 0) break;
      while (n > 0 && millis() < deadline) {
        if (client.available()) { int ch = client.read(); if (body.length() < 8000) body += (char)ch; n--; }
        else if (!client.connected()) break;
        else delay(2);
      }
    }
  } else {
    while ((client.connected() || client.available()) && millis() < deadline) {
      if (client.available()) { int ch = client.read(); if (body.length() < 8000) body += (char)ch; }
      else delay(2);
    }
  }
  client.stop();
  return status;
}

static bool parseReply(const String& body, VoiceCmd& out) {
  JsonDocument filter;
  filter["candidates"][0]["content"]["parts"][0]["text"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return false;
  const char* txt = doc["candidates"][0]["content"]["parts"][0]["text"];
  if (!txt) return false;
  JsonDocument r;
  if (deserializeJson(r, txt)) return false;
  out.transcript = r["transcript"] | "";
  out.device     = r["device"] | "NONE";
  out.action     = r["action"] | "UNKNOWN";
  out.mode       = r["mode"] | "NONE";
  out.fan        = r["fan"] | "NONE";
  out.value      = r["value"] | -1;
  return true;
}

GeminiStatus geminiInterpret(const uint8_t* wav, size_t wavLen, VoiceCmd& out, String& err) {
  if (cfg.apiKey.length() < 10) { err = "No API key"; return G_NO_KEY; }
  GeminiStatus last = G_NET;
  err = "Network error";
  for (size_t m = 0; m < GEMINI_MODEL_COUNT; m++) {
    String body;
    Serial.printf("[GEM] model %s heap=%u\n", GEMINI_MODELS[m], (unsigned)ESP.getFreeHeap());
    int st = tryModel(GEMINI_MODELS[m], wav, wavLen, body);
    Serial.printf("[GEM] status %d\n", st);
    if (st == 200) {
      if (parseReply(body, out)) return G_OK;
      err = "Bad reply"; last = G_PARSE; continue;
    }
    if (st == 401 || st == 403 || (st == 400 && body.indexOf("API_KEY_INVALID") >= 0)) {
      err = "API key rejected"; return G_AUTH;
    }
    if (st < 0) { err = "Network error"; last = G_NET; }
    else { err = "API HTTP " + String(st); last = G_HTTP; }
    delay(300);   // 400/404/429/5xx -> try next model
  }
  return last;
}
