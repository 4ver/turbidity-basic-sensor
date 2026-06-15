#include "sensor.h"
#include "config.h"

namespace sensor {

void begin() {
    // 12-bit resolution (0..4095). 11 dB attenuation lets the ADC read the full
    // ~0..3.3V swing of the turbidity sensor's output.
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_TURBIDITY_ADC, ADC_11db);
    analogSetPinAttenuation(PIN_VBAT_ADC, ADC_11db);
}

TurbidityReading read() {
    uint32_t accumulator = 0;
    uint16_t last = 0;

    for (uint8_t i = 0; i < TURBIDITY_SAMPLES; ++i) {
        last = analogRead(PIN_TURBIDITY_ADC);
        accumulator += last;
        delay(TURBIDITY_SAMPLE_DELAY_MS);
    }

    uint16_t average = accumulator / TURBIDITY_SAMPLES;

    // INVERTED LOGIC: this sensor outputs HIGH voltage for clear water and drops
    // toward 0V as suspended sediment increases. So clarity tracks the raw count
    // directly, while *turbidity* would be its inverse. We report clarity here as
    // a 0..100% scale = (average / 4095) * 100.
    uint8_t clarity = (uint8_t)((average * 100UL) / (uint16_t)ADC_MAX_COUNTS);

    return TurbidityReading{last, average, clarity};
}

float readBatteryVoltage() {
    // Single averaged read of the divider node. analogReadMilliVolts() uses the
    // chip's factory eFuse calibration, which is far more accurate than raw counts.
    uint32_t mv = analogReadMilliVolts(PIN_VBAT_ADC);
    return (mv / 1000.0f) * VBAT_DIVIDER;
}

}  // namespace sensor
