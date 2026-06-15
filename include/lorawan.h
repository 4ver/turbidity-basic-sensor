#pragma once

#include <Arduino.h>
#include "sensor.h"

namespace lorawan {
// Init LMIC, configure EU868, start OTAA join.
void begin();

// Must be called frequently (setup wait loops and loop()) to drive the LMIC state machine.
void poll();

bool isJoined();
bool isJoining();

// Queue an uplink on LoRaWAN port 1 (CSV payload). Returns false if not joined or radio busy.
bool queueReading(const TurbidityReading& reading, float batteryVoltage);

// Block until the most recently queued uplink completes (or timeout). Calls poll() internally.
bool waitForTxComplete(uint32_t timeoutMs);

// Block until OTAA join succeeds (or timeout). Calls poll() internally.
bool waitForJoin(uint32_t timeoutMs);

// Put radio to sleep before ESP32 deep sleep.
void sleep();
}  // namespace lorawan
