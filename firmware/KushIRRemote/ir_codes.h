#pragma once
#include <Arduino.h>
#include <IRremoteESP8266.h>

// Fixed-code (non-AC) profiles for TV / set-top box. AC units use IRac (stateful) instead.
// A code of 0 means "not available" and is skipped. Add your own brand by appending a row.
// To capture codes: any IR receiver + IRremoteESP8266 "IRrecvDumpV2" example.

enum IrFn : uint8_t { FN_POWER = 0, FN_VOL_UP, FN_VOL_DOWN, FN_MUTE, FN_CH_UP, FN_CH_DOWN, FN_COUNT };

struct IrProfile {
  const char* name;
  decode_type_t proto;
  uint16_t bits;
  uint16_t repeat;
  uint64_t code[FN_COUNT];   // POWER, VOL+, VOL-, MUTE, CH+, CH-
};

static const IrProfile kTvProfiles[] = {
  {"SAMSUNG", SAMSUNG, 32, 0, {0xE0E040BF, 0xE0E0E01F, 0xE0E0D02F, 0xE0E0F00F, 0xE0E048B7, 0xE0E008F7}},
  {"LG",      NEC,     32, 0, {0x20DF10EF, 0x20DF40BF, 0x20DFC03F, 0x20DF906F, 0x20DF00FF, 0x20DF807F}},
  {"SONY",    SONY,    12, 2, {0xA90,      0x490,      0xC90,      0x290,      0x090,      0x890}},
};

// Set-top boxes differ per operator. Fill in the codes for yours (NEC is the most common).
static const IrProfile kStbProfiles[] = {
  {"CUSTOM_NEC", NEC, 32, 0, {0, 0, 0, 0, 0, 0}},
};
