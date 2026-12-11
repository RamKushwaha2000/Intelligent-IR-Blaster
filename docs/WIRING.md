# Wiring

Board: 38-pin ESP32 Dev Module (ESP32-D0WD-V3 rev 3.1, 4 MB flash, no PSRAM), powered over USB.

| Subsystem | Part | Pin | ESP32 |
|---|---|---|---|
| Microphone | INMP441 | WS | GPIO 25 |
| | | SCK | GPIO 26 |
| | | SD | GPIO 33 |
| | | L/R | GND (left channel) |
| | | VDD / GND | 3V3 / GND |
| Display | SSD1306 128x64 I2C (0x3C) | SDA | GPIO 21 |
| | | SCL | GPIO 22 |
| | | VCC / GND | 3V3 / GND |
| IR board | 4-LED 940 nm blaster | IN | GPIO 4 |
| | | VIN / GND | 5V (VIN pin) / GND |
| Button | onboard BOOT | | GPIO 0 (active LOW) |

Reserved for the optional microSD / offline wake-word expansion: GPIO 13, 18, 19, 23 (VSPI). Not used by this firmware.

## IR stage (on the blaster board)

```
 5V ──┬───────────────┬──────────────┐
      │               │              │
   100µF+100nF     [33Ω]          [33Ω]        two parallel strings
      │               │              │
     GND          TSAL6400       TSAL6400
                      │              │
                  TSAL6400       TSAL6400
                      └──────┬───────┘
                             │ drain
 GPIO4 ──[100Ω]──┬── gate  AO3400A
                 │            │ source
              [10kΩ]          │
                 └────────────┴── GND
```

Per string: (5 V - 2 x ~1.35 V) / 33 ohm = ~70 mA, 0.16 W in each resistor (0.5 W part is fine). Total from the 5 V rail about 140 mA while the carrier is on, averaged lower because the 38 kHz carrier is about 1/3 duty.
