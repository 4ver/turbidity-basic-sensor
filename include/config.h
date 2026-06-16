#pragma once

// =============================================================================
// Coastal Turbidity Sensor - Hardware & Application Configuration
// Board: LILYGO TTGO LoRa32 V2.1_1.6 (ESP32-PICO-D4)
// All pin assignments below are for this specific board revision.
// =============================================================================

#include <Arduino.h>

// Set by PlatformIO build flag -D TEST_MODE=1 (see env:ttgo-lora32-v21-test).
#ifndef TEST_MODE
#define TEST_MODE 0
#endif

// Set by -D ADC_DIAG=1 (see env:ttgo-lora32-v21-adcdiag). Radio-free ADC noise
// isolation build; takes priority over TEST_MODE in main.cpp.
#ifndef ADC_DIAG
#define ADC_DIAG 0
#endif

// --- Device identity --------------------------------------------------------
// Short, unique-ish ID included in every LoRa payload so a base station can
// tell multiple buoys apart. Bump this per physical unit.
#define DEVICE_ID "CORK-TURB-01"

// --- Turbidity sensor (analog) ---------------------------------------------
// Signal wired to GPIO34 (ADC1_CH6, input-only). ADC1 is mandatory: ADC2 is
// unusable while the radio/Wi-Fi is active, so it must never be used here.
// WARNING: do NOT move this to GPIO33 — the LMIC board pinmap uses GPIO33 for
// the SX1276 DIO1 line, so the radio and ADC would fight over the same pin.
static const uint8_t  PIN_TURBIDITY_ADC = 34;
// The probe's OUT line is a pulsed/AC waveform (the module modulates its IR LED),
// NOT a steady DC level — confirmed with env:ttgo-lora32-v21-adcdiag. Sampling a
// handful of widely-spaced points aliases that waveform and gives wildly unstable
// readings. Instead we oversample fast (no inter-sample delay) to capture many
// full periods, then take the LED-on PLATEAU (mean of the top decile), which is
// the part that actually tracks water clarity. Plateau CV measured ~2.6% vs ~80%
// for the median of the same data.
static const uint16_t TURBIDITY_OVERSAMPLE_N = 512;  // ~55 ms @ ~9.3 kHz
static const uint8_t  TURBIDITY_PLATEAU_PCT  = 90;   // average samples above this percentile

// --- Battery voltage sense --------------------------------------------------
// On the V2.1.6 board VBAT is fed through a 2:1 divider into GPIO35 (ADC1_CH7).
// Reading = (adc / 4095) * Vref * divider_ratio. Vref ~3.3V, ratio = 2.0.
// NOTE: ESP32 ADC is non-linear near the rails; calibrate against a multimeter
// before trusting absolute values in the field.
static const uint8_t PIN_VBAT_ADC   = 35;
static const float   VBAT_DIVIDER   = 2.0f;
static const float   ADC_VREF       = 3.3f;
static const float   ADC_MAX_COUNTS = 4095.0f;    // 12-bit ADC

// --- LoRaWAN radio (SX1276) — PHY handled by MCCI LMIC --------------------
static const uint8_t PIN_LORA_SCK  = 5;
static const uint8_t PIN_LORA_MISO = 19;
static const uint8_t PIN_LORA_MOSI = 27;
static const uint8_t PIN_LORA_SS   = 18;   // NSS / chip select
static const uint8_t PIN_LORA_RST  = 23;
static const uint8_t PIN_LORA_DIO0 = 26;

// EU868: DR/SF configured in lorawan.cpp (DR_SF9 default).
static const int     LORA_TX_POWER_DBM = 14;   // EU868 max 14 dBm on most channels

// --- OLED (SSD1306, I2C) ----------------------------------------------------
static const uint8_t PIN_OLED_SDA = 21;
static const uint8_t PIN_OLED_SCL = 22;
static const int8_t  PIN_OLED_RST = 16;    // unused on V2.1.6 — touching GPIO16 causes WDT reset
static const uint8_t OLED_I2C_ADDR = 0x3C;
static const uint8_t OLED_WIDTH  = 128;
static const uint8_t OLED_HEIGHT = 64;

// --- Deep sleep -------------------------------------------------------------
// 15-minute duty cycle to preserve the 18650. Stored in microseconds because
// esp_sleep_enable_timer_wakeup() takes a us argument.
static const uint64_t SLEEP_MINUTES   = 15ULL;
static const uint64_t US_PER_SECOND   = 1000000ULL;
static const uint64_t SLEEP_DURATION_US = SLEEP_MINUTES * 60ULL * US_PER_SECOND;

// --- Night-only uplink window (UTC) -----------------------------------------
// Only production mode uses this gate. Once the node has learned real time via
// LoRaWAN DeviceTimeReq, it will only measure/uplink inside this UTC window.
// If time is still unknown (first boot / after a reset), the node is allowed one
// bootstrap uplink so it can learn the clock from the network.
static const bool    NIGHT_ONLY_UPLINKS      = true;
static const uint8_t NIGHT_WINDOW_START_UTC  = 21;  // inclusive
static const uint8_t NIGHT_WINDOW_END_UTC    = 5;   // exclusive; may wrap midnight
static const uint8_t NETWORK_TIME_RESYNC_HOURS = 24;  // refresh clock this often

// --- Test mode (continuous bench reporting) ---------------------------------
#if TEST_MODE
static const uint16_t TEST_REPORT_INTERVAL_MS = 2000;  // pause between cycles in loop()
#endif
