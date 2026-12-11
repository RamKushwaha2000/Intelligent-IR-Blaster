#pragma once
#include <Arduino.h>
#include "gemini.h"

// Returns 1 = user accepted, -1 = user aborted, 0 = timeout.
typedef int (*DecideFn)(uint32_t timeoutMs);

void irBegin();
String irExecute(const VoiceCmd& c, DecideFn decide);          // returns short text for the OLED
String irScan(const String& device, DecideFn decide);          // interactive protocol auto-sweep
