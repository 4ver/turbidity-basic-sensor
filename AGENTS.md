# Agent Guide — Coastal Turbidity Sensor

Guidance for AI agents and developers working in this repository.

## Project purpose

V1 proof-of-concept firmware for a **coastal turbidity sensor** near **Dursey** (Beara Peninsula, West Cork). The node reads an analog turbidity probe, joins **LoRaWAN (OTAA, EU868)** via The Things Network, uplinks readings, shows a brief debug view on the onboard OLED, then enters **deep sleep** to preserve the 18650 battery.

See [docs/project.md](docs/project.md) for product context and [docs/README.md](docs/README.md) for full documentation.

## Tech stack

| Item | Value |
|------|-------|
| Toolchain | PlatformIO Core (`pio`) |
| Framework | Arduino on ESP32 |
| Board | `ttgo-lora32-v21` — LILYGO TTGO LoRa32 V2.1_1.6 (ESP32-PICO-D4) |
| LoRaWAN | MCCI LMIC library (SX1276, EU868, OTAA) |
| Network | [The Things Network](https://console.thethings.network/) |
| Display | Adafruit SSD1306 + GFX (128×64 I2C OLED) |

## Repository layout

```
platformio.ini              # board, LMIC flags, libs
include/config.h            # pins, timing, device ID
include/secrets.h             # TTN OTAA keys (gitignored; copy from secrets.h.example)
include/lmic_project_config.h
include/*.h                 # sensor, lorawan, display, power
src/*.cpp
src/main.cpp                # join → measure → uplink → display → sleep
docs/lorawan-setup.md       # TTN registration + webhook integration
```

## Critical hardware constraints

1. **GPIO16 / OLED reset** — Do **not** use GPIO16 on TTGO V2.1.6. See [docs/troubleshooting.md](docs/troubleshooting.md#gpio16-oled-reset-boot-loop).

2. **ADC1 only for turbidity** — Sensor on GPIO34 (ADC1). Never ADC2 while radio active.

3. **Inverted sensor logic** — High ADC = clear water. The probe OUT line is a
   *pulsed* waveform, so `sensor::read()` fast-oversamples and uses the LED-on
   **plateau** (top-decile mean): `clarityPct = (plateau / 4095) * 100`. Do not
   revert to point/spaced sampling — it aliases the waveform.

4. **Deep sleep = full reboot** — Production cycle lives in `setup()`. Test mode uses `loop()`.

5. **LoRaWAN needs a gateway** — Node does not reach the internet directly; TTN + HTTP integration forwards to webhooks.

6. **Night-only uplinks use network time** — Production mode can learn UTC from
   LoRaWAN `DeviceTimeReq/Ans` and keep an RTC-memory estimate across deep sleep.
   If time is unknown after a reset, allow one bootstrap uplink so the node can
   learn the clock before enforcing quiet hours.

## Build, upload, monitor

```bash
pio run -t upload                              # production (deep sleep)
pio run -e ttgo-lora32-v21-test -t upload      # bench (continuous uplinks)
pio run -e ttgo-lora32-v21-adcdiag -t upload   # ADC noise diagnostic (radio off)
pio device monitor
```

Configure `include/secrets.h` before expecting OTAA join to succeed. See [docs/lorawan-setup.md](docs/lorawan-setup.md).

## LoRaWAN uplink format

**FPort 1** — CSV UTF-8 payload:

```
<DEVICE_ID>,<avg_adc>,<clarity_pct>,<battery_v>
```

TTN can forward this to webhook.site via an HTTP integration (documented in `docs/lorawan-setup.md`).

## Coding conventions

- **Config** → `include/config.h`; **TTN keys** → `include/secrets.h` (never commit)
- **Namespaces** — `sensor::`, `lorawan::`, `display::`, `power::`
- **LMIC** — call `lorawan::poll()` / `os_runloop_once()` while waiting for join or TX complete
- **No commits unless asked**

## Common tasks

| Task | Where to change |
|------|-----------------|
| TTN OTAA keys | `include/secrets.h` |
| Sleep interval | `SLEEP_MINUTES` in `config.h` |
| Night window | `NIGHT_ONLY_UPLINKS`, `NIGHT_WINDOW_*`, `NETWORK_TIME_RESYNC_HOURS` in `config.h` |
| Test report interval | `TEST_REPORT_INTERVAL_MS` in `config.h` |
| Turbidity sampling | `TURBIDITY_OVERSAMPLE_N`, `TURBIDITY_PLATEAU_PCT` in `config.h` |
| TX power / data rate | `LORA_TX_POWER_DBM`, `LMIC_setDrTxpow` in `lorawan.cpp` |
| Device ID | `DEVICE_ID` in `config.h` |

## Documentation index

| Doc | Contents |
|-----|----------|
| [docs/project.md](docs/project.md) | Product summary, deployment, V1 scope |
| [docs/lorawan-setup.md](docs/lorawan-setup.md) | TTN device registration, secrets, webhook.site |
| [docs/hardware.md](docs/hardware.md) | Board, wiring, pin map |
| [docs/dev-environment.md](docs/dev-environment.md) | PlatformIO, USB/upload |
| [docs/firmware-architecture.md](docs/firmware-architecture.md) | Runtime model, modules |
| [docs/troubleshooting.md](docs/troubleshooting.md) | Board bring-up issues |

## Out of scope (V1)

- Session persistence across power loss/reset (RTC resume survives deep sleep only; a reset re-joins)
- OTA updates, SD card logging, Wi-Fi on-device
