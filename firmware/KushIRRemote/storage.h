#pragma once
#include <Arduino.h>

// mode: 0 cool, 1 heat, 2 dry, 3 fan, 4 auto   fan: 0 auto, 1 low, 2 med, 3 high
struct AcState {
  bool power = false;
  uint8_t mode = 0;
  uint8_t temp = 24;
  uint8_t fan = 0;
};

struct Config {
  String ssid, pass, apiKey;
  String acProto    = "VOLTAS";   // IRremoteESP8266 protocol name
  String tvProfile  = "SAMSUNG";  // profile name from ir_codes.h
  String stbProfile = "";
  String lang       = "hinglish";
  AcState ac;
};

extern Config cfg;

bool storageLoad();            // true if Wi-Fi SSID + API key are present
void storageSaveCreds();
void storageSavePrefs();
void storageSaveAc();
bool storageForceProv();
void storageSetForceProv(bool v);
void storageClear();
