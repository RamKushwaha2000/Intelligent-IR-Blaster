#pragma once
#include <Arduino.h>

void uiBegin();
// Title bar + up to four 21-char lines.
void uiShow(const String& title, const String& a = "", const String& b = "",
            const String& c = "", const String& d = "");
// Live input level (0..100) with scrolling history, used during capture.
void uiLevel(uint8_t pct);
