# Troubleshooting & Bring-Up Findings

Notes from initial V1 bring-up (June 2026). Add new findings here as the project evolves.

## GPIO16 / OLED reset boot loop

**Symptom:** Board reboots endlessly. Serial shows:

```
rst:0x8 (TG1WDT_SYS_RESET)
[boot] Turbidity sensor waking...
[init] display...
```

OLED may show stale content from a **previous factory/demo sketch** (e.g. a clock/time display) because new firmware never reaches the display update.

**Cause:** On TTGO LoRa32 V2.1.6, using GPIO16 as the OLED reset pin triggers a **watchdog reset**. This affects:

- `pinMode(16, ...)` / `digitalWrite(16, ...)`
- Passing `16` as the reset pin to Adafruit SSD1306

**Fix (implemented in `src/display.cpp`):**

1. Construct driver with reset pin **`-1`**: `Adafruit_SSD1306(..., &Wire, -1)`
2. **Never touch GPIO16** in application code
3. Call `oled.begin(SSD1306_SWITCHCAPVCC, 0x3C, false, false)` — no library reset, no second `Wire.begin()`

**Reference:** [lnlp/LMIC-node#54](https://github.com/lnlp/LMIC-node/issues/54)

---

## USB serial not detected

**Symptom:** Board powers on (LEDs, OLED active) but `pio device list` shows no `/dev/cu.usbserial-*`.

**Causes observed:**

| Cause | How to tell |
|-------|-------------|
| Charge-only USB cable | Power works, no USB device in System Information |
| USB hub/dock data path | Try direct micro-USB → USB-C adapter into Mac |
| Accessory permission (macOS) | "Allow accessory to connect" prompt — tap Allow |

**Verify:**

```bash
pio device list
system_profiler SPUSBDataType | grep -iE "CP210|CH34|Serial|1A86"
```

This board enumerates as **CH340** (`1A86:55D4`), not Silicon Labs CP210x.

---

## Upload fails at high baud rate

**Symptom:**

```
A fatal error occurred: Unable to verify flash chip connection
(Packet content transfer stopped (received 8 bytes))
```

Occurs after stub connects, when switching to 921600 baud.

**Fix:** Set `upload_speed = 115200` in `platformio.ini`. Common with CH340 bridges through USB docks.

---

## Serial monitor shows nothing

**Symptom:** `pio device monitor` is blank.

**Causes:**

1. **Deep sleep** — firmware sleeps 15 min between cycles; press RESET or re-upload
2. **Missed boot window** — full cycle completes in ~3–4 s; open monitor before reset
3. **Wrong baud** — must be **115200**

---

## Floating ADC readings (~0)

**Symptom:** `raw=0 avg=0 clarity=0%` with no sensor wired.

**Expected.** GPIO34 floats without a connected sensor. Jumper to 3V3 or GND to verify ADC path before attaching the probe.

---

## LoRa TX OK with no receiver

**Symptom:** Serial shows `[lora] TX OK` but no gateway receives data.

**Expected for V1.** Firmware uses raw LoRa packets (not LoRaWAN). A matching receiver (second TTGO, LoRa stick, or gateway) must be on **868 MHz** with the same SF/BW settings defined in `config.h`.

---

## Battery voltage accuracy

**Symptom:** `vbat` reads ~4.28 V on USB/bench power; may differ from multimeter.

The ESP32 ADC is non-linear near rails. The 2:1 divider ratio can vary slightly by board revision. Calibrate `VBAT_DIVIDER` in `config.h` against a multimeter before field deployment.
