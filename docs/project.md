# Project — Coastal Turbidity Sensor (V1)

V1 proof-of-concept firmware for a battery-powered turbidity node intended for **Irish coastal waters near Dursey** (Beara Peninsula, West Cork). The board reads an analog turbidity probe, uplinks readings over **LoRaWAN (OTAA, EU868)** via [The Things Network](https://console.thethings.network/), shows a brief debug view on the onboard OLED, then **deep-sleeps** to preserve the 18650.

## Deployment

| Item | Detail |
|------|--------|
| **Field site** | Near Dursey — line of sight to TTN gateway **`allihies`** |
| **LoRaWAN testing** | Deferred until on site (no TTN gateway coverage in Cork city) |
| **Webhook** | TTN HTTP integration → [webhook.site](https://webhook.site) (see [lorawan-setup.md](lorawan-setup.md)) |

## Hardware summary

- **Board:** LILYGO TTGO LoRa32 V2.1_1.6 — see [hardware.md](hardware.md)
- **Power:** 3.7 V 18650 + onboard BMS; 1 W solar panel on the LILYGO charge circuit
- **Sensor:** Generic analog turbidity probe on **GPIO34** (3V3/GND, inverted logic)

## V1 behaviour

Each wake cycle (production):

1. OTAA join (re-joins each wake for now)
2. Sample turbidity — fast-oversample the pulsed probe (512 reads), report the LED-on plateau
3. Read battery voltage (GPIO35 divider)
4. LoRaWAN uplink — CSV on FPort 1: `device_id,avg_adc,clarity_pct,battery_v`
5. OLED status ~2 s
6. Power down radio + display → deep sleep **15 minutes**

**Test mode** (`pio run -e ttgo-lora32-v21-test`): continuous measure/uplink/display every 2 s, no deep sleep. See [dev-environment.md](dev-environment.md).

## Documentation map

| Doc | Contents |
|-----|----------|
| [hardware.md](hardware.md) | Pin map, wiring, inverted sensor logic |
| [firmware-architecture.md](firmware-architecture.md) | Modules, duty cycle, LMIC |
| [lorawan-setup.md](lorawan-setup.md) | TTN registration, secrets, webhook |
| [dev-environment.md](dev-environment.md) | PlatformIO build/upload/monitor |
| [troubleshooting.md](troubleshooting.md) | GPIO16, USB, upload quirks |
| [AGENTS.md](../AGENTS.md) | Agent/contributor quick reference |

## V1 out of scope

- LoRaWAN session persistence across deep sleep
- OTA, SD logging, on-device Wi-Fi
- NTU/FNU calibration curve (raw ADC + clarity % only)
