# Kushbotics Universal AI Voice-Controlled IR Remote

Plug-and-play smart-home IR hub on an **ESP32 (ESP32-D0WD-V3)**: set up from a browser over Bluetooth, control AC / TV / set-top box by voice in **English, Hindi or Hinglish** through **Gemini**, and transmit universal IR from a 4-LED 940 nm board.

> "AC 24 pe kar do" -> `{device: AC, action: SET_TEMP, value: 24}` -> Voltas/Coolix/... IR frame.

## Features

* **Bluetooth-to-browser setup (Web Bluetooth).** First boot (or 3 s BOOT hold) starts a BLE GATT service; `web/index.html` sends Wi-Fi SSID, password, Gemini key and appliance preferences. The device tests the Wi-Fi before saving, then reboots.
* **NVS storage.** Credentials, preferences and the last AC state survive power loss. BLE RAM is released on every normal boot.
* **Universal IR.** `IRremoteESP8266` `IRac` for ACs (VOLTAS/MarQ, COOLIX, TCL112AC, MIDEA, GREE, DAIKIN, and more) plus fixed-code TV/STB profiles (NEC, SAMSUNG, SONY; RC5/RC6 supported by adding a profile). **Protocol auto-sweep**: cycles candidates, you tap BOOT when the appliance responds.
* **Voice.** INMP441 -> 16 kHz/16-bit WAV -> Gemini with a JSON response schema. Base64 is streamed in 3 KB chunks over TLS (no PSRAM needed). Falls back across models on 400/404/429/5xx.
* **OLED UI.** Setup prompts, live input level, recognised command, active protocol, Wi-Fi/API errors.
* **Offline expansion.** VSPI pins (13/18/19/23) left free for microSD and an Edge Impulse wake-word model.

## Repository layout

```
firmware/KushIRRemote/   Arduino/PlatformIO sketch
  KushIRRemote.ino         setup/loop, button, voice flow, serial console
  config.h                 pins and tunables
  storage.*                NVS (Preferences)
  provision.*              BLE GATT provisioning + Wi-Fi test
  audio.*                  INMP441 I2S capture, DC filter, VAD, WAV
  gemini.*                 streaming HTTPS client, schema, failover
  ir_engine.*  ir_codes.h  IRac + fixed-code profiles + auto-sweep
  ui.*                     SSD1306 screens
web/index.html           Web Bluetooth setup page
docs/                    WIRING, HARDWARE_REVIEW, TROUBLESHOOTING
```

## Hardware

See [docs/WIRING.md](docs/WIRING.md). Summary: INMP441 WS/SCK/SD = GPIO 25/26/33 (L/R to GND); SSD1306 SDA/SCL = GPIO 21/22 (0x3C); IR board IN = GPIO 4, VIN = 5 V; BOOT = GPIO 0.

## Build and flash

**PlatformIO (recommended)**

```bash
pio run -t upload
pio device monitor
```

**Arduino IDE**: install *esp32 by Espressif* **2.0.17**, board *ESP32 Dev Module*, partition **Huge APP (3MB No OTA)**, and libraries `IRremoteESP8266` (>=2.8.6), `Adafruit SSD1306`, `Adafruit GFX Library`, `ArduinoJson` (v7). Open `firmware/KushIRRemote/KushIRRemote.ino`.

## First-time setup

1. Get a Gemini API key at <https://aistudio.google.com>.
2. Serve the setup page: `cd web && python3 -m http.server 8000`, open `http://localhost:8000` in Chrome/Edge (or host `web/` on GitHub Pages). iPhone: use the Bluefy browser.
3. Power the remote. OLED shows **BLE Setup** and `Kush-IR-XXXX`.
4. **Connect**, fill in Wi-Fi (2.4 GHz) and API key, choose your AC protocol (default VOLTAS), **Save**. The remote joins Wi-Fi, stores everything and reboots.

To change settings later: **hold BOOT for 3 s** while running (release when told to). Never hold BOOT while pressing reset/EN; that enters download mode.

## Using it

* **Tap BOOT**, speak, pause. Examples: "AC 24 pe kar do", "AC band karo", "thoda thanda", "AC cool mode me karo", "fan tez", "turn off the TV", "volume 5 badha do", "set-top box mute".
* **Find your AC protocol**: say "scan AC" (or serial `scan ac`). Turn the AC off first. For each candidate the remote sends "ON, cool, 24 C"; **tap BOOT** when the AC beeps, **hold 3 s** to quit. Same for `scan TV` / `scan STB`.
* Serial console (115200): `status`, `scan ac`, `ir AC SET_TEMP 24`, `ir TV VOL_UP 3`, `prov`, `reset`.

## Tuning

`config.h`: `AUDIO_GAIN_SHIFT`, `AUDIO_MAX_SECONDS`, `GEMINI_MODELS`, `AC_REMOTE_MODEL`, optional `GEMINI_ROOT_CA`. TV/STB codes: `ir_codes.h`.

## Status and limits

Written against Arduino-ESP32 **2.0.17** and IRremoteESP8266 2.8.x. It has not been compiled or run on hardware yet; expect to fix small API drifts on first build. Core 3.x uses the deprecated legacy I2S driver (works with a warning). See [docs/HARDWARE_REVIEW.md](docs/HARDWARE_REVIEW.md) for security notes (unverified TLS by default, unauthenticated BLE setup window, plaintext NVS).

## License

MIT, see [LICENSE](LICENSE).
