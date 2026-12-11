# Hardware and spec review: what was wrong or risky, and what changed

| # | Issue in the original spec | Fix in this repo |
|---|---|---|
| 1 | "Long-press BOOT on power-up to re-provision": holding GPIO 0 LOW while the chip resets puts it in ROM download mode, so the sketch never runs. | Re-provisioning is a **runtime** 3 s hold. The firmware waits for release **before** restarting. |
| 2 | INMP441 outputs 24-bit samples left-justified in 32-bit slots; reading as 16-bit gives noise. | I2S is read as 32-bit, shifted by `AUDIO_GAIN_SHIFT` (13, i.e. 8x gain, because the mic is quiet), DC-blocked, clamped to int16. |
| 3 | "~64 KB WAV buffer" is only about 2 s of 16 kHz audio, and the stated "AC 24 pe kar do" can clip. | 96 KB static buffer = 3 s, plus end-of-speech detection so short phrases are sent short. Tune `AUDIO_MAX_SECONDS`. |
| 4 | "IRremoteESP8266 v2.9.0+": I could not confirm that tag exists. | Pinned to `^2.8.6` (latest release I know of). |
| 5 | BLE + Wi-Fi + TLS + all IR protocols does not fit the default 1.2 MB app partition. | Use partition scheme **Huge APP (3 MB No OTA)** (set in `platformio.ini`). |
| 6 | Built-in BLE stack uses a lot of heap; freeing it "after Wi-Fi connects" is not reliable (`BLEDevice::deinit` cannot be undone). | Provisioning runs in its own boot; after save the device reboots. Normal boots call `esp_bt_controller_mem_release()` before anything else. |
| 7 | API key in the URL query string leaks into logs. | Sent as the `x-goog-api-key` header. |
| 8 | HTTPS to Gemini needs a response parser that copes with chunked encoding and fails over on more than just 429/503. | Manual HTTP/1.1 with chunked decoding; fails over on 400/404/429/5xx; stops on bad key (401/403/API_KEY_INVALID). |
| 9 | Gemini 2.5 "thinking" tokens add latency to a simple classification. | `thinkingBudget: 0`. |
| 10 | Web Bluetooth does not work from iOS Safari and needs HTTPS or localhost. | Documented; use Chrome/Edge or Bluefy, serve `web/` locally or via GitHub Pages. |
| 11 | MOSFET datasheet figure "RDS(on) <= 48 mohm at 2.5 V" could not be verified here. | Irrelevant at ~140 mA (drop under 10 mV); please check your datasheet if you change the load. |
| 12 | Single protocol list for all appliances. | AC uses stateful `IRac`; TV/STB use fixed-code profiles (`ir_codes.h`). Sweep supports both. |

## Things that remain your call

* **TLS verification is off by default** (`setInsecure`). Paste a root CA into `GEMINI_ROOT_CA` to enable it.
* **BLE provisioning is unauthenticated** but only active in the setup window (first boot or after a 3 s hold) and requires physical access to press the button. The API key is stored unencrypted in NVS unless you enable ESP32 flash encryption.
* **Set-top-box codes** are operator specific; `kStbProfiles` ships empty.
* The IR LEDs are driven well within the 100 mA DC limit, so there is no headroom problem; if you want more range, TSAL6400 tolerates higher *pulsed* current, but that needs a lower resistor and a duty-cycle check.
* Fixed 38 kHz bit-banging can jitter if heavy Wi-Fi traffic coincides with a burst; the sketch only transmits after the HTTPS call has finished.
