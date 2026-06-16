#pragma once

#include <Arduino.h>
#include "config.h"
#include "sensor.h"

namespace lorawan {
// Init LMIC + radio and apply EU868 settings. Does NOT start a join — call
// tryResume()/startJoin() afterwards so the caller controls the join policy.
void begin();

// Restore a LoRaWAN session saved in RTC memory before the last deep sleep.
// Returns true if a valid session was resumed (skip the OTAA join entirely).
bool tryResume();

// Start a fresh OTAA join. Use only when tryResume() returned false.
void startJoin();

// Snapshot the live session keys + uplink frame counter into RTC memory so the
// next wake can resume without re-joining. Call before sleep().
void saveSession();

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
