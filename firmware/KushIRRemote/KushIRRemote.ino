/*
  Kushbotics Universal AI Voice-Controlled IR Remote
  ESP32-D0WD-V3 | INMP441 | SSD1306 | 4x TSAL6400 IR board on GPIO4
  See README.md. Board: "ESP32 Dev Module", Partition: "Huge APP (3MB No OTA)", core 2.0.17.
*/
#include <Arduino.h>
#include <WiFi.h>
#include <esp_bt.h>
#include "config.h"
#include "storage.h"
#include "ui.h"
#include "audio.h"
#include "gemini.h"
#include "ir_engine.h"
#include "provision.h"

#ifdef SET_LOOP_TASK_STACK_SIZE
SET_LOOP_TASK_STACK_SIZE(16 * 1024);   // TLS handshake needs more than the default 8 KB
#endif

// ---------------- Button (GPIO0, active LOW) ----------------
enum Btn { B_NONE, B_TAP, B_LONG };
static bool pressed = false, longFired = false, hintShown = false;
static uint32_t pressT = 0, lastEdge = 0;

static Btn btnPoll() {
  bool down = digitalRead(PIN_BUTTON) == LOW;
  uint32_t now = millis();
  if (down && !pressed) {
    if (now - lastEdge < 30) return B_NONE;
    pressed = true; longFired = false; hintShown = false; pressT = now; lastEdge = now;
    return B_NONE;
  }
  if (down && pressed && !longFired) {
    uint32_t held = now - pressT;
    if (held >= LONG_PRESS_MS) { longFired = true; return B_LONG; }
    if (held >= 1000 && !hintShown) { hintShown = true; uiShow("Setup mode?", "Keep holding BOOT", "for Bluetooth setup"); }
  }
  if (!down && pressed) {
    pressed = false; lastEdge = now;
    if (!longFired && now - pressT >= 40) return B_TAP;
  }
  return B_NONE;
}

static void waitRelease() { while (digitalRead(PIN_BUTTON) == LOW) delay(10); delay(80); pressed = false; }

// Used by the protocol auto-sweep: tap = "it worked", long hold = quit.
static int scanDecide(uint32_t ms) {
  uint32_t t = millis();
  while (millis() - t < ms) {
    Btn b = btnPoll();
    if (b == B_TAP) return 1;
    if (b == B_LONG) { waitRelease(); return -1; }
    delay(10);
  }
  return 0;
}

// ---------------- Helpers ----------------
static void showHome() {
  String l1 = WiFi.status() == WL_CONNECTED ? "WiFi OK " + String(WiFi.RSSI()) + "dBm" : "WiFi: offline";
  String l2 = "AC " + cfg.acProto + (cfg.ac.power ? " " + String(cfg.ac.temp) + "C" : " off");
  String l3 = "TV:" + cfg.tvProfile + " STB:" + (cfg.stbProfile.length() ? cfg.stbProfile : "-");
  uiShow("Kushbotics IR", l1, l2, l3, "Tap=talk Hold=setup");
}

static bool wifiConnect(uint32_t timeoutMs) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  uiShow("Wi-Fi", "Connecting to", cfg.ssid);
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < timeoutMs) delay(250);
  return WiFi.status() == WL_CONNECTED;
}

static void enterProvisioning() {
  uiShow("Setup mode", "Release BOOT button", "to continue...");
  while (digitalRead(PIN_BUTTON) == LOW) delay(10);   // resetting while GPIO0 is LOW would enter ROM download mode
  delay(150);
  storageSetForceProv(true);
  ESP.restart();
}

static void voiceFlow() {
  if (WiFi.status() != WL_CONNECTED) { uiShow("Offline", "Wi-Fi not connected", "Hold BOOT 3s to", "change Wi-Fi"); delay(2000); return; }
  uiShow("Listening...", "Speak now");
  size_t wavLen = audioRecord(uiLevel);
  if (!wavLen) { uiShow("No speech heard", "Tap and try again"); delay(1500); return; }

  uiShow("Thinking...", "Asking Gemini");
  VoiceCmd cmd; String err;
  GeminiStatus st = geminiInterpret(audioWav(), wavLen, cmd, err);
  if (st != G_OK) { uiShow("Gemini error", err, st == G_AUTH ? "Hold BOOT: re-setup" : "Try again"); delay(2500); return; }

  Serial.printf("[CMD] \"%s\" -> %s %s val=%d mode=%s fan=%s\n", cmd.transcript.c_str(),
                cmd.device.c_str(), cmd.action.c_str(), cmd.value, cmd.mode.c_str(), cmd.fan.c_str());
  uiShow("Heard:", cmd.transcript, cmd.device + " " + cmd.action);
  delay(600);
  String result = irExecute(cmd, scanDecide);
  uiShow("Done", result);
  Serial.println("[IR] " + result);
  delay(1500);
}

static void serialCommands() {
  if (!Serial.available()) return;
  String l = Serial.readStringUntil('\n'); l.trim();
  if (!l.length()) return;
  if (l == "reset")  { storageClear(); Serial.println("NVS cleared"); ESP.restart(); }
  else if (l == "prov") enterProvisioning();
  else if (l == "status") Serial.printf("heap=%u min=%u wifi=%d ac=%s tv=%s\n", ESP.getFreeHeap(), ESP.getMinFreeHeap(), WiFi.status(), cfg.acProto.c_str(), cfg.tvProfile.c_str());
  else if (l.startsWith("scan ")) { String d = l.substring(5); d.toUpperCase(); uiShow("Scanning", d); Serial.println(irScan(d, scanDecide)); showHome(); }
  else if (l.startsWith("ir ")) {   // ir <DEVICE> <ACTION> [value]   e.g.  ir AC SET_TEMP 24
    VoiceCmd c; int a = l.indexOf(' ', 3), b = a > 0 ? l.indexOf(' ', a + 1) : -1;
    c.device = l.substring(3, a); c.device.toUpperCase();
    c.action = b > 0 ? l.substring(a + 1, b) : l.substring(a + 1); c.action.toUpperCase();
    if (b > 0) c.value = l.substring(b + 1).toInt();
    Serial.println(irExecute(c, scanDecide));
    showHome();
  } else Serial.println("cmds: status | scan ac|tv|stb | ir AC SET_TEMP 24 | prov | reset");
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\nKushbotics IR Remote v" FW_VERSION);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_IR_TX, OUTPUT);
  digitalWrite(PIN_IR_TX, LOW);          // LEDs off until the IR library takes over
  uiBegin();
  uiShow("Kushbotics IR", "Booting v" FW_VERSION);

  bool haveCreds = storageLoad();
  if (!haveCreds || storageForceProv()) provisionRun();   // never returns

  // Normal mode: BLE is not needed again until the next provisioning boot -> give its RAM back.
  esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);

  irBegin();
  if (!wifiConnect(WIFI_CONNECT_TIMEOUT_MS)) {
    uiShow("Wi-Fi FAILED", cfg.ssid, "Will keep retrying", "Hold BOOT 3s: setup");
    delay(3000);
  }
  Serial.printf("[SYS] heap=%u\n", ESP.getFreeHeap());
  showHome();
}

void loop() {
  static uint32_t lastHome = 0;
  Btn b = btnPoll();
  if (b == B_TAP)  { voiceFlow(); showHome(); lastHome = millis(); }
  if (b == B_LONG) enterProvisioning();
  serialCommands();
  if (millis() - lastHome > 5000) { lastHome = millis(); if (!pressed) showHome(); }
  delay(5);
}
