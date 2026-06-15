#pragma once

#include <Arduino.h>

// Result of one turbidity measurement burst.
struct TurbidityReading {
    uint16_t raw;        // the final (most recent) raw ADC sample
    uint16_t average;    // mean of TURBIDITY_SAMPLES rapid samples
    uint8_t  clarityPct; // 0 = opaque, 100 = crystal clear (inverted-logic derived)
};

namespace sensor {
// Configure ADC1 for the turbidity input.
void begin();

// Take TURBIDITY_SAMPLES rapid readings from GPIO33 and average them to reject
// electrical noise. Returns both the raw and averaged counts.
TurbidityReading read();

// Read the 18650 pack voltage via the GPIO35 divider. Returns volts.
float readBatteryVoltage();
}  // namespace sensor
