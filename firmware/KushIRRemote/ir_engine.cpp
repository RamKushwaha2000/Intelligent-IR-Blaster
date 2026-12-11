#include "ir_engine.h"
#include "config.h"
#include "storage.h"
#include "ui.h"
#include "ir_codes.h"
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRac.h>
#include <IRutils.h>

// The library bit-bangs the 38 kHz carrier and disables interrupts per burst internally,
// so Wi-Fi/BLE ISRs cannot stretch a mark.
static IRsend irsend(PIN_IR_TX);
static IRac   irac(PIN_IR_TX);

static const stdAc::opmode_t kModes[] = {
  stdAc::opmode_t::kCool, stdAc::opmode_t::kHeat, stdAc::opmode_t::kDry,
  stdAc::opmode_t::kFan,  stdAc::opmode_t::kAuto };
static const char* const kModeNames[] = {"COOL", "HEAT", "DRY", "FAN", "AUTO"};
static const stdAc::fanspeed_t kFans[] = {
  stdAc::fanspeed_t::kAuto, stdAc::fanspeed_t::kLow,
  stdAc::fanspeed_t::kMedium, stdAc::fanspeed_t::kHigh };
static const char* const kFanNames[] = {"AUTO", "LOW", "MED", "HIGH"};

// Candidate protocols for the AC auto-sweep (most common in India first).
static const decode_type_t kAcCandidates[] = {
  VOLTAS, COOLIX, TCL112AC, MIDEA, GREE, DAIKIN, HITACHI_AC, PANASONIC_AC, MITSUBISHI_AC,
  SAMSUNG_AC, FUJITSU_AC, CARRIER_AC64, HAIER_AC, ELECTRA_AC, KELVINATOR, TOSHIBA_AC, LG2, TECO };
#define AC_CAND_COUNT (sizeof(kAcCandidates) / sizeof(kAcCandidates[0]))

void irBegin() { irsend.begin(); }

static int indexOf(const char* const* names, int n, const String& s) {
  for (int i = 0; i < n; i++) if (s.equalsIgnoreCase(names[i])) return i;
  return -1;
}

static bool acSend(const AcState& s, decode_type_t proto) {
  irac.next.protocol = proto;
  irac.next.model    = AC_REMOTE_MODEL;
  irac.next.power    = s.power;
  irac.next.mode     = kModes[s.mode];
  irac.next.celsius  = true;
  irac.next.degrees  = s.temp;
  irac.next.fanspeed = kFans[s.fan];
  return irac.sendAc();
}

static String acText() {
  if (!cfg.ac.power) return "AC OFF";
  return "AC " + String(cfg.ac.temp) + "C " + kModeNames[cfg.ac.mode];
}

static String doAc(const VoiceCmd& c) {
  decode_type_t proto = strToDecodeType(cfg.acProto.c_str());
  if (proto == decode_type_t::UNKNOWN || !IRac::isProtocolSupported(proto))
    return "AC proto not set: say 'scan AC'";

  AcState s = cfg.ac;
  const String& a = c.action;
  int step = c.value > 0 ? c.value : 1;
  if      (a == "POWER_ON")     s.power = true;
  else if (a == "POWER_OFF")    s.power = false;
  else if (a == "POWER_TOGGLE") s.power = !s.power;
  else if (a == "SET_TEMP") {
    if (c.value < 16 || c.value > 30) return "AC temp must be 16-30";
    s.temp = c.value; s.power = true;
  }
  else if (a == "TEMP_UP")   { s.temp = (uint8_t)min(30, (int)s.temp + step); s.power = true; }
  else if (a == "TEMP_DOWN") { s.temp = (uint8_t)max(16, (int)s.temp - step); s.power = true; }
  else if (a == "SET_MODE") {
    int m = indexOf(kModeNames, 5, c.mode);
    if (m < 0) return "AC mode unclear";
    s.mode = m; s.power = true;
  }
  else if (a == "SET_FAN") {
    int f = indexOf(kFanNames, 4, c.fan);
    if (f < 0) return "AC fan unclear";
    s.fan = f;
  }
  else return "AC: can't do " + a;

  if (!acSend(s, proto)) return "AC send failed";
  cfg.ac = s;
  storageSaveAc();
  return acText();
}

// ---- TV / STB ----
static const IrProfile* profiles(bool stb, size_t& n) {
  if (stb) { n = sizeof(kStbProfiles) / sizeof(kStbProfiles[0]); return kStbProfiles; }
  n = sizeof(kTvProfiles) / sizeof(kTvProfiles[0]);
  return kTvProfiles;
}

static const IrProfile* selected(bool stb) {
  size_t n; const IrProfile* l = profiles(stb, n);
  const String& want = stb ? cfg.stbProfile : cfg.tvProfile;
  for (size_t i = 0; i < n; i++) if (want.equalsIgnoreCase(l[i].name)) return &l[i];
  return &l[0];
}

static bool sendFn(const IrProfile& p, IrFn f, int reps) {
  uint64_t code = p.code[f];
  if (!code) return false;
  for (int r = 0; r < reps; r++) {
    if (!irsend.send(p.proto, code, p.bits, p.repeat)) return false;
    if (r + 1 < reps) delay(120);
  }
  return true;
}

static String doAv(bool stb, const VoiceCmd& c) {
  const String& a = c.action;
  const char* dev = stb ? "STB" : "TV";
  int fn = -1, reps = 1;
  if (a == "POWER_ON" || a == "POWER_OFF" || a == "POWER_TOGGLE") fn = FN_POWER;   // power is a toggle on these remotes
  else if (a == "MUTE") fn = FN_MUTE;
  else if (a == "VOL_UP") fn = FN_VOL_UP;
  else if (a == "VOL_DOWN") fn = FN_VOL_DOWN;
  else if (a == "CH_UP") fn = FN_CH_UP;
  else if (a == "CH_DOWN") fn = FN_CH_DOWN;
  if (fn < 0) return String(dev) + ": can't do " + a;
  if ((fn == FN_VOL_UP || fn == FN_VOL_DOWN || fn == FN_CH_UP || fn == FN_CH_DOWN) && c.value > 1)
    reps = min(c.value, 20);
  const IrProfile* p = selected(stb);
  if (!sendFn(*p, (IrFn)fn, reps)) return String(dev) + ": no code for " + p->name;
  return String(dev) + " " + p->name + " " + a;
}

String irExecute(const VoiceCmd& c, DecideFn decide) {
  if (c.action == "SCAN" && c.device != "NONE") return irScan(c.device, decide);
  if (c.device == "AC")  return doAc(c);
  if (c.device == "TV")  return doAv(false, c);
  if (c.device == "STB") return doAv(true, c);
  return "Not understood";
}

String irScan(const String& dev, DecideFn decide) {
  if (dev == "AC") {
    AcState t; t.power = true; t.mode = 0; t.temp = 24; t.fan = 0;
    for (size_t i = 0; i < AC_CAND_COUNT; i++) {
      decode_type_t p = kAcCandidates[i];
      if (!IRac::isProtocolSupported(p)) continue;
      String name = typeToString(p);
      uiShow("Scan AC " + String(i + 1) + "/" + String(AC_CAND_COUNT), name, "Did the AC respond?", "Tap = YES", "Hold 3s = quit");
      acSend(t, p); delay(400); acSend(t, p);
      int r = decide(6000);
      if (r > 0) { cfg.acProto = name; cfg.ac = t; storageSavePrefs(); storageSaveAc(); return "AC = " + name; }
      if (r < 0) return "Scan cancelled";
    }
    return "No AC protocol matched";
  }
  bool stb = (dev == "STB");
  if (!stb && dev != "TV") return "Scan: pick AC, TV or STB";
  size_t n; const IrProfile* l = profiles(stb, n);
  for (size_t i = 0; i < n; i++) {
    if (!l[i].code[FN_POWER]) continue;
    uiShow(String("Scan ") + dev + " " + String(i + 1) + "/" + String(n), l[i].name, "Did it respond?", "Tap = YES", "Hold 3s = quit");
    sendFn(l[i], FN_POWER, 1);
    int r = decide(5000);
    if (r > 0) {
      (stb ? cfg.stbProfile : cfg.tvProfile) = l[i].name;
      storageSavePrefs();
      return String(dev) + " = " + l[i].name;
    }
    if (r < 0) return "Scan cancelled";
  }
  return String("No ") + dev + " profile matched";
}
