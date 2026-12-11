# Troubleshooting

| Symptom | Check |
|---|---|
| Sketch too big | Partition scheme must be *Huge APP (3MB No OTA)*. |
| `Failed to connect ... Wrong boot mode` on upload | Hold BOOT while "Connecting..." shows, release after upload starts. |
| OLED blank | I2C address 0x3C? Some modules are 0x3D; edit `OLED_ADDR`. Serial log says "SSD1306 not found". |
| "No speech heard" | Raise gain (`AUDIO_GAIN_SHIFT` 12), lower `AUDIO_VAD_MIN_THRESHOLD`, speak after "Listening". Confirm INMP441 L/R is on GND. |
| Audio sounds clipped | Raise `AUDIO_GAIN_SHIFT` to 14. |
| "API key rejected" | Hold BOOT 3 s and re-enter the key. |
| "API HTTP 429" on every model | Free-tier quota; wait or enable billing. |
| "API HTTP 404/400" on every model | A model name in `GEMINI_MODELS` was retired; update from ai.google.dev. |
| Network error | 2.4 GHz Wi-Fi only. Serial `status` shows heap; keep above ~60 KB. |
| AC does not react | Serial: `scan ac` or say "scan AC". Turn the AC OFF first so the "power on" test frame is visible. For Voltas 122LZF remotes set `AC_REMOTE_MODEL 1`. |
| IR range is short | Check LED polarity, 33 ohm resistors, MOSFET orientation (G-S-D), supply from 5 V not 3.3 V. Point at a wall. Check the emitter with a phone camera. |
| Brown-outs / resets | Use a good USB cable/port; keep the 100 uF and 100 nF capacitors close to the LEDs. |
| Web page cannot find device | Chrome/Edge only; serve over `http://localhost` or HTTPS; device must be in setup mode (OLED shows "BLE Setup"). |

## Serial console (115200)

`status`, `scan ac|tv|stb`, `ir AC SET_TEMP 24`, `ir TV VOL_UP 3`, `prov`, `reset` (erase NVS).
