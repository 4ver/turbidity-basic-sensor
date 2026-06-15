# Coastal Turbidity Sensor

V1 firmware for a LILYGO TTGO LoRa32 V2.1 turbidity node — analog probe, LoRaWAN uplink (TTN, EU868), OLED debug, 15-minute deep sleep. Field deployment near **Dursey**; LoRaWAN via the **`allihies`** gateway.

## Prerequisites

- [PlatformIO](https://platformio.org/) (`brew install platformio`)
- USB data cable (micro-USB)
- TTN end device credentials — [docs/lorawan-setup.md](docs/lorawan-setup.md)

## Getting started

```bash
cd turbidity-basic-sensor
cp include/secrets.h.example include/secrets.h   # add TTN keys; file is gitignored

pio run -t upload                                  # production
pio run -e ttgo-lora32-v21-test -t upload          # bench / sensor wiring
pio device monitor                                 # serial @ 115200
```

Use **test mode** on the bench; re-flash production before deploying. LoRaWAN join needs a gateway in range (test on site, not Cork city).

## Documentation

Full details in **[docs/](docs/)** — hardware, LoRaWAN setup, troubleshooting, architecture. Start with [docs/README.md](docs/README.md).
