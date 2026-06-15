# Firmware Architecture

## Runtime model

ESP32 deep sleep clears RAM. Every wake is a **cold boot** into `setup()`.

**Production:** OTAA join → sample → LoRaWAN uplink → OLED → deep sleep 15 min.

**Test mode** (`ttgo-lora32-v21-test`): join once in background, then `loop()` polls LMIC and uplinks every 2 s.

```
┌─────────┐    ┌──────────┐    ┌─────────┐    ┌──────────────┐    ┌─────────┐    ┌────────────┐
│  Boot   │───▶│ OTAA     │───▶│ Sample  │───▶│ LoRaWAN      │───▶│ OLED    │───▶│ Deep sleep │
│         │    │ join     │    │ + vbat  │    │ uplink FPort1│    │ 2 s     │    │ 15 min     │
└─────────┘    └──────────┘    └─────────┘    └──────────────┘    └─────────┘    └────────────┘
                     │                                │
                     └──────── TTN → gateway ─────────┘
```

Implementation: `src/main.cpp`, `src/lorawan.cpp`

## Module responsibilities

| Module | Files | Role |
|--------|-------|------|
| `config` | `include/config.h` | Pins, sleep timing, device ID |
| `secrets` | `include/secrets.h` | TTN JoinEUI, DevEUI, AppKey (gitignored) |
| `sensor` | `sensor.h` / `sensor.cpp` | ADC, 10-sample average, clarity %, vbat |
| `lorawan` | `lorawan.h` / `lorawan.cpp` | MCCI LMIC, OTAA, uplink queue, event handler |
| `display` | `display.h` / `display.cpp` | SSD1306 status screen |
| `power` | `power.h` / `power.cpp` | GPIO idle, timer wakeup, deep sleep |

## LoRaWAN uplink

- **Region:** EU868 (LMIC `CFG_eu868`)
- **Activation:** OTAA (`LMIC_startJoining()`)
- **FPort:** 1
- **Payload:** CSV `DEVICE_ID,avg_adc,clarity_pct,battery_v`
- **Data rate:** SF9 (`DR_SF9`), fixed ADR off for PoC

Downlink/webhook delivery is configured on TTN, not in firmware. See [lorawan-setup.md](lorawan-setup.md).

## LMIC integration notes

- `lorawan::poll()` must run while waiting for join or TX complete
- `onEvent()` in `lorawan.cpp` handles `EV_JOINED`, `EV_TXCOMPLETE`, etc.
- Pin map uses SX1276 DIO0=26, DIO1=33, DIO2=32 per TTGO V2.1.6 schematic

## Extension points

- **Session persistence** — save OTAA session to RTC/flash to skip re-join each wake
- **ADR** — enable once TTN device profile is tuned
- **Binary payload** — replace CSV with compact struct + TTN payload formatter
- **Confirmed uplinks** — set confirmed flag in `LMIC_setTxData2`
