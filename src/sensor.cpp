#include "sensor.h"
#include "config.h"

#include <stdlib.h>

namespace sensor {

static int cmpU16(const void* a, const void* b) {
    const uint16_t va = *static_cast<const uint16_t*>(a);
    const uint16_t vb = *static_cast<const uint16_t*>(b);
    return (va > vb) - (va < vb);
}

void begin() {
    // 12-bit resolution (0..4095). 11 dB attenuation lets the ADC read the full
    // ~0..3.3V swing of the turbidity sensor's output.
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_TURBIDITY_ADC, ADC_11db);
    analogSetPinAttenuation(PIN_VBAT_ADC, ADC_11db);
}

TurbidityReading read() {
    // The probe OUT line is pulsed, so a single point read is meaningless. We grab
    // a fast burst (no inter-sample delay) covering many waveform periods, then
    // base clarity on the LED-on plateau instead of the duty-cycle-skewed mean.
    static uint16_t buf[TURBIDITY_OVERSAMPLE_N];

    uint32_t fullSum = 0;
    for (uint16_t i = 0; i < TURBIDITY_OVERSAMPLE_N; ++i) {
        const uint16_t s = analogRead(PIN_TURBIDITY_ADC);
        buf[i] = s;
        fullSum += s;
    }
    const uint16_t fullMean = fullSum / TURBIDITY_OVERSAMPLE_N;

    // Sort so we can take a true percentile. The LED-on plateau lives in the top
    // band; the dark troughs and transitions sit below. A percentile (rather than
    // a fraction of the peak) is robust to the odd 4095 outlier — a handful of
    // spikes can't drag the whole band up because they're only ~10% of samples.
    qsort(buf, TURBIDITY_OVERSAMPLE_N, sizeof(uint16_t), cmpU16);
    const uint16_t minSample = buf[0];
    const uint16_t maxSample = buf[TURBIDITY_OVERSAMPLE_N - 1];

    const uint16_t plateauStart =
        static_cast<uint16_t>((static_cast<uint32_t>(TURBIDITY_OVERSAMPLE_N) *
                               TURBIDITY_PLATEAU_PCT) / 100);
    uint32_t plateauSum = 0;
    for (uint16_t i = plateauStart; i < TURBIDITY_OVERSAMPLE_N; ++i) {
        plateauSum += buf[i];
    }
    const uint16_t plateauCount = TURBIDITY_OVERSAMPLE_N - plateauStart;
    const uint16_t plateau = static_cast<uint16_t>(plateauSum / plateauCount);

    // INVERTED LOGIC: the probe outputs HIGH voltage for clear water and drops
    // toward 0V as suspended sediment increases, so clarity tracks the plateau
    // directly: clarityPct = (plateau / 4095) * 100.
    const uint8_t clarity = static_cast<uint8_t>((plateau * 100UL) / (uint16_t)ADC_MAX_COUNTS);

    return TurbidityReading{fullMean, plateau, clarity,
                            minSample, maxSample,
                            static_cast<uint8_t>(plateauCount > 255 ? 255 : plateauCount)};
}

float readBatteryVoltage() {
    // Single averaged read of the divider node. analogReadMilliVolts() uses the
    // chip's factory eFuse calibration, which is far more accurate than raw counts.
    uint32_t mv = analogReadMilliVolts(PIN_VBAT_ADC);
    return (mv / 1000.0f) * VBAT_DIVIDER;
}

}  // namespace sensor
