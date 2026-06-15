# Hardware

## Board

**LILYGO TTGO LoRa32 V2.1_1.6** (ESP32-PICO-D4)

| Feature | Detail |
|---------|--------|
| PlatformIO board ID | `ttgo-lora32-v21` |
| MCU | ESP32-PICO-D4 @ 240 MHz |
| Flash / RAM | 4 MB / 320 KB |
| LoRa radio | SX1276, EU868 (915 MHz variant exists — this project uses 868 MHz) |
| Display | 0.96" 128×64 SSD1306 OLED (I2C) |
| Power | 18650 cell + onboard BMS; solar via built-in charge circuit |
| USB-UART | CH340 (appears as `USB Single Serial`, WCH `1A86:55D4`) |

## Pin map (V2.1.6)

Defined in `include/config.h` and confirmed against PlatformIO variant `ttgo-lora32-v21new`.

### Turbidity sensor (external)

| Signal | GPIO | Notes |
|--------|------|-------|
| OUT | **33** | ADC1 only. Also labeled `LORA_D1` on schematic — safe for analog input when LoRa uses DIO0. |
| VCC | 3V3 | **Not 5V** |
| GND | GND | |

### Battery voltage

| Signal | GPIO | Notes |
|--------|------|-------|
| VBAT sense | **35** | 2:1 divider; multiply reading by 2.0 for pack voltage |

### LoRa (SX1276, SPI)

| Signal | GPIO |
|--------|------|
| SCK | 5 |
| MISO | 19 |
| MOSI | 27 |
| CS / SS | 18 |
| RST | 23 |
| DIO0 | 26 |

### OLED (I2C)

| Signal | GPIO | Notes |
|--------|------|-------|
| SDA | 21 | |
| SCL | 22 | |
| RST | 16 | **Do not use in firmware** — see [troubleshooting.md](troubleshooting.md) |

I2C address: `0x3C`

## Turbidity sensor logic

The generic analog turbidity probe uses **inverted output**:

| ADC reading (12-bit) | Water condition |
|----------------------|-----------------|
| ~3500–4095 | Crystal clear |
| Mid range | Moderate turbidity |
| ~0 | Heavy turbidity / opaque |

Firmware converts averaged ADC to **clarity %** = `(average / 4095) × 100`.

## Bench testing without sensor

With nothing wired to GPIO33, the pin floats and readings are noise (often ~0). To verify ADC wiring before the sensor arrives:

- Jumper GPIO33 → **3V3** → expect ~4095 / ~100% clarity
- Jumper GPIO33 → **GND** → expect ~0 / ~0% clarity

## Power budget notes

- Duty cycle: wake → measure → TX → 2 s OLED → deep sleep **15 minutes**
- Turbidity sensor is powered from the always-on 3V3 rail; GPIO33 is set to `INPUT` before sleep to avoid sinking current through the ADC input
- LoRa radio and OLED are explicitly powered down before deep sleep
