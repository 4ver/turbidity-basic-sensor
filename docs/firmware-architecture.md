# Firmware Architecture

## Runtime model

ESP32 deep sleep clears RAM. Every wake is a **cold boot** into `setup()`. The
LoRaWAN session is stashed in **RTC memory** (`RTC_DATA_ATTR`), which survives
deep sleep, so wakes resume the session instead of re-joining. A true power
cycle / reset clears RTC memory and forces a fresh OTAA join.

**Production:** resume session (or OTAA join on first boot) → learn/restore UTC via
LoRaWAN DeviceTimeReq → only sample/uplink inside the configured UTC night window
→ save session + time → deep sleep 15 min.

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
| `sensor` | `sensor.h` / `sensor.cpp` | ADC fast-oversample (512 reads), plateau (top-decile) clarity %, min/max, vbat |
| `lorawan` | `lorawan.h` / `lorawan.cpp` | MCCI LMIC, OTAA, RTC session resume, DeviceTimeReq clock sync, uplink queue, event handler |
| `display` | `display.h` / `display.cpp` | SSD1306 status screen |
| `power` | `power.h` / `power.cpp` | GPIO idle, timer wakeup, deep sleep |

## LoRaWAN uplink

- **Region:** EU868 (LMIC `CFG_eu868`)
- **Activation:** OTAA (`LMIC_startJoining()`)
- **FPort:** 1
- **Payload:** CSV `DEVICE_ID,avg_adc,clarity_pct,battery_v`
- **Data rate:** SF9 (`DR_SF9`), fixed ADR off for PoC

Downlink/webhook delivery is configured on TTN, not in firmware. See [lorawan-setup.md](lorawan-setup.md).

`avg_adc` carries the **plateau** value (see Sensing below), not a simple mean.

## Sensing (why plateau, not mean)

The analog turbidity probe does **not** output a steady DC voltage — its OUT line
is a pulsed/AC waveform (the module modulates its IR LED). Reading a handful of
widely-spaced points aliases that waveform and produces wildly unstable values
(the old "30–50% oscillation"). This was confirmed with the radio fully off, so
it is a property of the sensor, not RF or the ESP32 ADC.

`sensor::read()` instead **fast-oversamples** (`TURBIDITY_OVERSAMPLE_N` reads with
no inter-sample delay, ~55 ms at ~9.3 kHz) to capture many full periods, then
reports the **LED-on plateau** = mean of samples at/above the
`TURBIDITY_PLATEAU_PCT` percentile. The plateau is the part that tracks water
clarity; using a percentile (rather than a fraction of the peak) makes it robust
to the occasional 4095 outlier. Measured plateau variation dropped from ~27% to
single digits.

**Diagnostic build** (`ttgo-lora32-v21-adcdiag`): radio is never initialised; it
sweeps sampling strategies and prints percentile stability. Use
`tools/capture_adc_diag.py` to capture/analyse. This is how the pulsed-output
behaviour was characterised.

## LMIC integration notes

- `lorawan::poll()` must run while waiting for join or TX complete
- `onEvent()` in `lorawan.cpp` handles `EV_JOINED`, `EV_TXCOMPLETE`, etc.
- **Network time:** `LMIC_requestNetworkTime()` piggybacks `DeviceTimeReq` onto the
  next uplink. `LMIC_getNetworkTimeReference()` yields GPS-epoch time, which the
  firmware converts to UTC seconds and persists in RTC memory across deep sleep.
  If time is unknown (first boot / after reset), production mode allows one
  bootstrap uplink so the node can learn the clock.
- Pin map uses SX1276 DIO0=26, **DIO1=33**, DIO2=32 per TTGO V2.1.6 schematic.
  GPIO33 is therefore reserved for the radio — the turbidity ADC lives on GPIO34
  (do not move it back to 33).
- **Session resume:** `tryResume()` restores `netid/devaddr/nwkKey/artKey` and the
  uplink frame counter from RTC via `LMIC_setSession()`. `saveSession()` snapshots
  them back (with the incremented counter) just before `sleep()`.

## Extension points

- **Session persistence to flash** — RTC survives sleep but not power loss; persist
  to NVS to also survive resets (watch flash wear / frame-counter rollback rules)
- **ADR** — enable once TTN device profile is tuned
- **Binary payload** — replace CSV with compact struct + TTN payload formatter
- **Confirmed uplinks** — set confirmed flag in `LMIC_setTxData2`
