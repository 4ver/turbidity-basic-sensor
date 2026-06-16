#pragma once

#include <Arduino.h>

// Result of one turbidity measurement (a fast oversample of the pulsed probe).
struct TurbidityReading {
    uint16_t raw;        // mean of ALL oversamples (duty-cycle dependent; diagnostics only)
    uint16_t average;    // plateau = mean of the top decile; the clarity signal
    uint8_t  clarityPct; // 0 = opaque, 100 = crystal clear (plateau / ADC_MAX * 100)
    uint16_t minSample;  // smallest oversample
    uint16_t maxSample;  // largest oversample
    uint8_t  validCount; // count of samples in the plateau band that fed `average`
};

namespace sensor {
// Configure ADC1 for the turbidity input.
void begin();

// Fast-oversample the probe (TURBIDITY_OVERSAMPLE_N reads, no delay) to capture
// many full cycles of its pulsed output, then report the LED-on plateau as the
// clarity signal. See config.h for why we use the plateau rather than the mean.
TurbidityReading read();

// Read the 18650 pack voltage via the GPIO35 divider. Returns volts.
float readBatteryVoltage();
}  // namespace sensor
