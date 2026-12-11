#include "provision.h"
#include "config.h"
#include "storage.h"
#include "ui.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <esp_system.h>

// Keep in sync with web/index.html
#define SVC_UUID    "7a1e0001-4b55-4c48-8d10-6b7573686f74"
#define UUID_SSID   "7a1e0002-4b55-4c48-8d10-6b7573686f74"
#define UUID_PASS   "7a1e0003-4b55-4c48-8d10-6b7573686f74"
#define UUID_KEY    "7a1e0004-4b55-4c48-8d10-6b7573686f74"
#define UUID_PREFS  "7a1e0005-4b55-4c48-8d10-6b7573686f74"
#define UUID_CMD    "7a1e0006-4b55-4c48-8d10-6b7573686f74"
#define UUID_STATUS "7a1e0007-4b55-4c48-8d10-6b7573686f74"

static BLECharacteristic *chSsid, *chPass, *chKey, *chPrefs, *chCmd, *chStatus;
static volatile bool saveReq = false, bleConnected = false;
static String pSsid, pPass, pKey, pPrefs;
static bool haveSsid = false, havePass = false;

static void notify(const String& s) {
  Serial.println("[BLE] status: " + s);
  chStatus->setValue((uint8_t*)s.c_str(), s.length());
  if (bleConnected) chStatus->notify();
}

class WriteCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    String v = String(c->getValue().c_str());      // std::string (core 2.x) or String (core 3.x)
    if (c == chSsid)       { pSsid = v; haveSsid = true; }
    else if (c == chPass)  { pPass = v; havePass = true; }
    else if (c == chKey)   { v.trim(); pKey = v; }
    else if (c == chPrefs) { pPrefs = v; }
    else if (c == chCmd)   { v.trim(); if (v == "SAVE") saveReq = true; }
  }
};

class SrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { bleConnected = true; }
  void onDisconnect(BLEServer*) override { bleConnected = false; BLEDevice::startAdvertising(); }
};

static BLECharacteristic* mk(BLEService* svc, const char* uuid, uint32_t props) {
  return svc->createCharacteristic(uuid, props);
}

static void waitButtonReleased() {          // never reset while BOOT is held: GPIO0 low at reset = ROM download mode
  while (digitalRead(PIN_BUTTON) == LOW) delay(10);
  delay(80);
}

static void applyPrefs() {
  if (!pPrefs.length()) return;
  JsonDocument d;
  if (deserializeJson(d, pPrefs)) return;
  if (d["ac"].is<const char*>())   cfg.acProto    = d["ac"].as<String>();
  if (d["tv"].is<const char*>())   cfg.tvProfile  = d["tv"].as<String>();
  if (d["stb"].is<const char*>())  cfg.stbProfile = d["stb"].as<String>();
  if (d["lang"].is<const char*>()) cfg.lang       = d["lang"].as<String>();
}

static void handleSave() {
  String ssid = pSsid, pass = pPass, key = pKey;
  if (!haveSsid || !ssid.length()) { ssid = cfg.ssid; pass = cfg.pass; }   // allow prefs-only updates
  if (!key.length()) key = cfg.apiKey;
  if (!ssid.length() || !key.length()) { notify("FAIL:EMPTY"); return; }

  notify("CONNECTING");
  uiShow("BLE Setup", "Testing Wi-Fi...", ssid);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < WIFI_CONNECT_TIMEOUT_MS) delay(250);
  if (WiFi.status() != WL_CONNECTED) {
    notify("FAIL:WIFI");
    WiFi.disconnect(true);
    uiShow("BLE Setup", "Wi-Fi FAILED", "Check SSID/password", "and try again");
    return;
  }
  cfg.ssid = ssid; cfg.pass = pass; cfg.apiKey = key;
  applyPrefs();
  storageSaveCreds();
  storageSavePrefs();
  notify("OK");
  uiShow("Saved!", "Wi-Fi connected", "Rebooting...");
  delay(2500);                 // let the BLE notification reach the browser
  ESP.restart();               // reboot frees all BLE heap for TLS
}

void provisionRun() {
  storageSetForceProv(false);   // one-shot: a power cycle returns to normal mode
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_BT);
  char name[24];
  snprintf(name, sizeof(name), "%s%02X%02X", DEVICE_NAME_PREFIX, mac[4], mac[5]);

  BLEDevice::init(name);
  BLEDevice::setMTU(185);
  BLEServer* srv = BLEDevice::createServer();
  srv->setCallbacks(new SrvCb());
  BLEService* svc = srv->createService(SVC_UUID);
  static WriteCb cb;
  chSsid  = mk(svc, UUID_SSID,  BLECharacteristic::PROPERTY_WRITE);
  chPass  = mk(svc, UUID_PASS,  BLECharacteristic::PROPERTY_WRITE);
  chKey   = mk(svc, UUID_KEY,   BLECharacteristic::PROPERTY_WRITE);
  chPrefs = mk(svc, UUID_PREFS, BLECharacteristic::PROPERTY_WRITE);
  chCmd   = mk(svc, UUID_CMD,   BLECharacteristic::PROPERTY_WRITE);
  chStatus = mk(svc, UUID_STATUS, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  chStatus->addDescriptor(new BLE2902());
  chSsid->setCallbacks(&cb); chPass->setCallbacks(&cb); chKey->setCallbacks(&cb);
  chPrefs->setCallbacks(&cb); chCmd->setCallbacks(&cb);
  chStatus->setValue("READY");
  svc->start();

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();

  uiShow("BLE Setup", name, "Open setup page in", "Chrome and tap Connect", "BOOT tap = cancel");
  Serial.printf("[BLE] advertising as %s\n", name);

  bool hadCfg = cfg.ssid.length() && cfg.apiKey.length();
  uint32_t t0 = millis();
  while (true) {
    if (saveReq) { saveReq = false; handleSave(); }
    if (digitalRead(PIN_BUTTON) == LOW) {
      delay(50);
      if (digitalRead(PIN_BUTTON) == LOW) { waitButtonReleased(); ESP.restart(); }
    }
    if (hadCfg && millis() - t0 > PROVISION_TIMEOUT_MS) ESP.restart();
    delay(20);
  }
}
