#include "storage.h"
#include <Preferences.h>

Config cfg;
static Preferences prefs;
#define NS "kush"

bool storageLoad() {
  prefs.begin(NS, false);   // read/write so the namespace is created on first boot (no NVS error spam)
  cfg.ssid       = prefs.getString("ssid", "");
  cfg.pass       = prefs.getString("pass", "");
  cfg.apiKey     = prefs.getString("key", "");
  cfg.acProto    = prefs.getString("ac", "VOLTAS");
  cfg.tvProfile  = prefs.getString("tv", "SAMSUNG");
  cfg.stbProfile = prefs.getString("stb", "");
  cfg.lang       = prefs.getString("lang", "hinglish");
  cfg.ac.power   = prefs.getBool("acPwr", false);
  cfg.ac.mode    = prefs.getUChar("acMode", 0);
  cfg.ac.temp    = prefs.getUChar("acTemp", 24);
  cfg.ac.fan     = prefs.getUChar("acFan", 0);
  prefs.end();
  if (cfg.ac.temp < 16 || cfg.ac.temp > 30) cfg.ac.temp = 24;
  return cfg.ssid.length() > 0 && cfg.apiKey.length() > 0;
}

void storageSaveCreds() {
  prefs.begin(NS, false);
  prefs.putString("ssid", cfg.ssid);
  prefs.putString("pass", cfg.pass);
  prefs.putString("key", cfg.apiKey);
  prefs.end();
}

void storageSavePrefs() {
  prefs.begin(NS, false);
  prefs.putString("ac", cfg.acProto);
  prefs.putString("tv", cfg.tvProfile);
  prefs.putString("stb", cfg.stbProfile);
  prefs.putString("lang", cfg.lang);
  prefs.end();
}

void storageSaveAc() {
  prefs.begin(NS, false);
  prefs.putBool("acPwr", cfg.ac.power);
  prefs.putUChar("acMode", cfg.ac.mode);
  prefs.putUChar("acTemp", cfg.ac.temp);
  prefs.putUChar("acFan", cfg.ac.fan);
  prefs.end();
}

bool storageForceProv() {
  prefs.begin(NS, false);
  bool v = prefs.getBool("force", false);
  prefs.end();
  return v;
}

void storageSetForceProv(bool v) {
  prefs.begin(NS, false);
  prefs.putBool("force", v);
  prefs.end();
}

void storageClear() {
  prefs.begin(NS, false);
  prefs.clear();
  prefs.end();
}
