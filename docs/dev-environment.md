# Development Environment

## Prerequisites

- **PlatformIO Core** — install via Homebrew: `brew install platformio`
- **USB data cable** — many micro-USB cables are charge-only; power without data is a common bring-up trap
- **macOS USB-C dock** — works once a data-capable cable is used; may need "Allow accessory to connect" on first plug-in

## Project commands

```bash
# Production — one cycle per wake, 15 min deep sleep
pio run
pio run -t upload

# Test mode — continuous measure / TX / display (bench use)
pio run -e ttgo-lora32-v21-test -t upload
pio device monitor

pio device list            # show connected serial ports
```

### Test mode

Use `env:ttgo-lora32-v21-test` while wiring the sensor or watching live readings. The board stays awake and repeats every **2 seconds** (configurable via `TEST_REPORT_INTERVAL_MS` in `config.h`).

Serial banner: `[boot] TEST MODE — continuous reporting`

Re-flash the default env before deploying to the field.

## Board detection

When connected correctly, PlatformIO should show:

```
/dev/cu.usbserial-XXXXXXXX
Description: USB Single Serial
Hardware ID: USB VID:PID=1A86:55D4 ...
```

Verify with:

```bash
pio device list
ls /dev/cu.*
```

## Upload settings

In `platformio.ini`:

| Setting | Value | Why |
|---------|-------|-----|
| `monitor_speed` | 115200 | Matches `Serial.begin(115200)` and ESP32 bootloader |
| `upload_speed` | 115200 | CH340 + USB dock fails at 921600 with flash verify error |

If upload fails with *"Unable to verify flash chip connection"*, lower `upload_speed` further (try 460800 or keep 115200).

## Serial monitoring

Expected boot log on a healthy board:

```
[boot] TEST MODE — LoRaWAN continuous reporting
[lorawan] joined
[meas] raw=0 avg=0 clarity=0% vbat=4.28V
[lorawan] uplink OK
```

The board then sleeps for 15 minutes. To capture logs:

1. Press the physical **RESET** button, then run `pio device monitor`, or
2. Re-run `pio run -t upload` (hard reset at end of flash)

In non-interactive environments, `pio device monitor` may fail with a TTY error; use pyserial or read `/dev/cu.usbserial-*` directly at 115200 baud.

## IDE integration

PlatformIO scaffold includes `.vscode/extensions.json` recommending the PlatformIO IDE extension. C/C++ IntelliSense is generated under `.vscode/` (partially gitignored).

## First-time platform download

Initial `pio run` downloads the ESP32 platform, toolchain, and libraries (~hundreds of MB). Subsequent builds are much faster (~15–25 s).
