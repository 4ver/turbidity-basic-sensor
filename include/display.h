#pragma once

#include <Arduino.h>
#include "sensor.h"

namespace display {
// Initialise the SSD1306 over I2C. Returns false if the panel isn't found.
bool begin();

// Render the debug view: raw sample, averaged value, clarity %, battery, and
// the LoRa TX outcome.
void showStatus(const TurbidityReading& reading, float batteryVoltage, bool txOk);

// Blank the panel and power it down ahead of deep sleep.
void sleep();
}  // namespace display
