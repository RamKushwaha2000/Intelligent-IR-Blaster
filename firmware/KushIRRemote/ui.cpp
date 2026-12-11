#include "ui.h"
#include "config.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);
static bool oledOk = false;
static uint8_t hist[21];

void uiBegin() {
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  Wire.setClock(400000);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (!oledOk) { Serial.println("[UI] SSD1306 not found at 0x3C - continuing headless"); return; }
  oled.setTextColor(SSD1306_WHITE);
  oled.clearDisplay();
  oled.display();
}

static String clip(const String& s) { return s.length() > 21 ? s.substring(0, 21) : s; }

void uiShow(const String& title, const String& a, const String& b, const String& c, const String& d) {
  Serial.printf("[UI] %s | %s | %s | %s | %s\n", title.c_str(), a.c_str(), b.c_str(), c.c_str(), d.c_str());
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextWrap(false);
  oled.setCursor(0, 0);  oled.print(clip(title));
  oled.drawFastHLine(0, 10, 128, SSD1306_WHITE);
  const String* lines[4] = { &a, &b, &c, &d };
  for (int i = 0; i < 4; i++) {
    oled.setCursor(0, 14 + i * 12);
    oled.print(clip(*lines[i]));
  }
  oled.display();
}

void uiLevel(uint8_t pct) {
  if (!oledOk) return;
  if (pct > 100) pct = 100;
  memmove(hist, hist + 1, sizeof(hist) - 1);
  hist[sizeof(hist) - 1] = pct;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setCursor(0, 0);  oled.print("Listening...");
  oled.drawFastHLine(0, 10, 128, SSD1306_WHITE);
  for (int i = 0; i < 21; i++) {
    int h = hist[i] * 50 / 100;
    if (h < 1) h = 1;
    oled.fillRect(i * 6, 63 - h, 5, h, SSD1306_WHITE);
  }
  oled.display();
}
