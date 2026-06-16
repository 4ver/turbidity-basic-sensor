// =============================================================================
// Coastal Turbidity Sensor - V1 Proof of Concept
// LILYGO TTGO LoRa32 V2.1_1.6 (ESP32-PICO-D4) / Arduino framework
//
// PRODUCTION (TEST_MODE=0)
// ------------------------
// OTAA join → one uplink → deep sleep for SLEEP_MINUTES. Each wake re-joins
// (PoC; session persistence can be added later to skip re-join).
//
// TEST MODE (TEST_MODE=1, env:ttgo-lora32-v21-test)
// -------------------------------------------------
// OTAA join once, then loop: measure → LoRaWAN uplink → OLED every 2 s.
// =============================================================================

#include <Arduino.h>

#include "config.h"
#include "sensor.h"
#include "lorawan.h"
#include "display.h"
#include "power.h"

static bool g_oledOk = false;

#if ADC_DIAG
// =============================================================================
// ADC isolation diagnostic (env:ttgo-lora32-v21-adcdiag)
// The radio is NEVER initialised in this build — no SPI.begin, no LMIC, no join.
// That makes it the cleanest possible "RF off" control. Each cycle sweeps four
// sampling strategies on the same pin so we can see whether the 0,0,high,high
// burst pattern is a settling / sample-and-hold artifact rather than RF.
// =============================================================================
static const uint8_t DIAG_N = 16;

static void diagRun(const char* tag, uint16_t interDelayMs, bool discardFirst,
                    uint16_t settleMs, uint8_t dummyReads) {
    uint16_t s[DIAG_N];

    if (settleMs) {
        delay(settleMs);
    }
    for (uint8_t i = 0; i < dummyReads; ++i) {
        (void)analogRead(PIN_TURBIDITY_ADC);
        delay(2);
    }

    for (uint8_t i = 0; i < DIAG_N; ++i) {
        if (discardFirst) {
            (void)analogRead(PIN_TURBIDITY_ADC);  // throw away a possibly-stale S/H read
        }
        s[i] = analogRead(PIN_TURBIDITY_ADC);
        delay(interDelayMs);
    }

    uint16_t mn = 4095, mx = 0;
    uint32_t sum = 0, vsum = 0;
    uint8_t zeros = 0, valid = 0;
    for (uint8_t i = 0; i < DIAG_N; ++i) {
        if (s[i] < mn) mn = s[i];
        if (s[i] > mx) mx = s[i];
        sum += s[i];
        if (s[i] == 0) ++zeros;
        if (s[i] > 500) { ++valid; vsum += s[i]; }
    }

    Serial.printf("[diag_%s]", tag);
    for (uint8_t i = 0; i < DIAG_N; ++i) {
        Serial.printf(" %u", s[i]);
    }
    Serial.println();
    Serial.printf(
        "[stat_%s] min=%u max=%u mean=%lu zeros=%u/%u valid(>500)=%u meanValid=%lu\n",
        tag, mn, mx, (unsigned long)(sum / DIAG_N), zeros, DIAG_N, valid,
        (unsigned long)(valid ? vsum / valid : 0));
}

static void diagSetup() {
    Serial.begin(115200);
    delay(50);
    Serial.println();
    Serial.println(F("[boot] ADC DIAG MODE — radio never initialised"));
    Serial.printf("[boot] pin=GPIO%u samples=%u\n", PIN_TURBIDITY_ADC, DIAG_N);
    sensor::begin();
}

// Fast oversample: hammer the ADC with no inter-sample delay so we capture many
// full periods of whatever waveform the sensor is emitting, then report robust
// statistics. If the OUT line is a pulsed/AC signal, the high percentiles should
// be stable cycle-to-cycle even while min/mean swing.
static const uint16_t DIAG_FAST_N = 512;

static int cmp_u16(const void* a, const void* b) {
    return (int)(*(const uint16_t*)a) - (int)(*(const uint16_t*)b);
}

static void diagRunFast() {
    static uint16_t buf[DIAG_FAST_N];

    const uint32_t t0 = micros();
    for (uint16_t i = 0; i < DIAG_FAST_N; ++i) {
        buf[i] = analogRead(PIN_TURBIDITY_ADC);
    }
    const uint32_t elapsedUs = micros() - t0;

    uint32_t sum = 0;
    for (uint16_t i = 0; i < DIAG_FAST_N; ++i) sum += buf[i];
    const uint16_t mean = sum / DIAG_FAST_N;

    qsort(buf, DIAG_FAST_N, sizeof(uint16_t), cmp_u16);
    const uint16_t p10 = buf[DIAG_FAST_N / 10];
    const uint16_t med = buf[DIAG_FAST_N / 2];
    const uint16_t p90 = buf[(DIAG_FAST_N * 9) / 10];
    const uint16_t p99 = buf[(DIAG_FAST_N * 99) / 100];

    // Mean of the top 10% — the LED-on plateau if the signal is pulsed.
    uint32_t topSum = 0;
    const uint16_t topStart = (DIAG_FAST_N * 9) / 10;
    for (uint16_t i = topStart; i < DIAG_FAST_N; ++i) topSum += buf[i];
    const uint16_t plateau = topSum / (DIAG_FAST_N - topStart);

    Serial.printf(
        "[fast] n=%u us=%lu min=%u p10=%u med=%u mean=%u p90=%u p99=%u max=%u plateau=%u\n",
        DIAG_FAST_N, (unsigned long)elapsedUs, buf[0], p10, med, mean, p90, p99,
        buf[DIAG_FAST_N - 1], plateau);
}

static void diagLoop() {
    Serial.println(F("=== cycle ==="));
    diagRun("A_base", 5, false, 0, 0);       // current production timing
    diagRun("B_slow", 50, false, 0, 0);      // 10x inter-sample spacing
    diagRun("D_settle", 5, false, 250, 3);   // long initial settle + dummy reads
    diagRunFast();                            // fast oversample + percentiles
    delay(2000);
}
#endif  // ADC_DIAG

#if !TEST_MODE
static bool isWithinNightWindow(uint32_t unixTime) {
    if (!NIGHT_ONLY_UPLINKS || unixTime == 0) {
        return true;
    }
    const uint8_t hourUtc = static_cast<uint8_t>((unixTime / 3600UL) % 24UL);
    if (NIGHT_WINDOW_START_UTC < NIGHT_WINDOW_END_UTC) {
        return hourUtc >= NIGHT_WINDOW_START_UTC && hourUtc < NIGHT_WINDOW_END_UTC;
    }
    return hourUtc >= NIGHT_WINDOW_START_UTC || hourUtc < NIGHT_WINDOW_END_UTC;
}
#endif

static bool sendWithRetry(const TurbidityReading& reading, float vbat) {
    if (!lorawan::isJoined()) {
        Serial.println(lorawan::isJoining() ? F("[lorawan] waiting for join...")
                                            : F("[lorawan] not joined"));
        return false;
    }

#if !TEST_MODE
    const bool wantsTimeSync = lorawan::shouldResyncNetworkTime();
    if (wantsTimeSync) {
        if (lorawan::requestNetworkTime()) {
            Serial.println(F("[time] requesting network time on next uplink"));
        } else {
            Serial.println(F("[time] network time request already pending"));
        }
    }
#endif

    // One retry: a single missed uplink shouldn't cost us a whole cycle.
    for (uint8_t attempt = 1; attempt <= 2; ++attempt) {
        if (lorawan::queueReading(reading, vbat) &&
            lorawan::waitForTxComplete(30000)) {
            return true;
        }
        Serial.printf("[lorawan] uplink attempt %u failed\n", attempt);
    }
    return false;
}

#if TEST_MODE
// Exponential moving average of clarity so the bench serial line is readable
// instead of jumping every 2 s. ALPHA ~0.3 = light smoothing.
static float smoothedClarity(uint8_t clarityPct) {
    static float ema = -1.0f;
    const float alpha = 0.3f;
    if (ema < 0.0f) {
        ema = clarityPct;
    } else {
        ema = alpha * clarityPct + (1.0f - alpha) * ema;
    }
    return ema;
}

#endif

static bool runMeasurementCycle() {
    TurbidityReading reading = sensor::read();
    float vbat = sensor::readBatteryVoltage();

#if TEST_MODE
    Serial.printf(
        "[meas] plateau=%u clarity=%u%% (smooth=%.0f%%) range=[%u..%u] mean=%u n=%u vbat=%.2fV\n",
        reading.average, reading.clarityPct, smoothedClarity(reading.clarityPct),
        reading.minSample, reading.maxSample, reading.raw, reading.validCount, vbat);
#else
    Serial.printf("[meas] raw=%u avg=%u clarity=%u%% vbat=%.2fV\n",
                  reading.raw, reading.average, reading.clarityPct, vbat);
#endif

    bool txOk = sendWithRetry(reading, vbat);
    Serial.println(txOk ? F("[lorawan] uplink OK") : F("[lorawan] uplink FAIL"));

    if (g_oledOk) {
        display::showStatus(reading, vbat, txOk);
    }

    return txOk;
}

void setup() {
#if ADC_DIAG
    diagSetup();
    return;  // radio + cycle intentionally never run in diagnostic build
#endif

    Serial.begin(115200);
    delay(50);
    Serial.println();

#if TEST_MODE
    Serial.println(F("[boot] TEST MODE — measure → uplink → display every 2s"));
#else
    Serial.println(F("[boot] Turbidity sensor waking..."));
#endif

    sensor::begin();

    g_oledOk = display::begin();
    if (!g_oledOk) {
        Serial.println(F("[warn] OLED not detected (continuing headless)"));
    }

    lorawan::begin();

#if TEST_MODE
    // Bench mode always re-joins on boot; the loop() drives the state machine.
    lorawan::startJoin();
#else
    // Production: resume the previous session straight out of deep sleep so we
    // skip the costly OTAA join. Only join fresh on first boot / power cycle.
    if (lorawan::tryResume()) {
        Serial.println(F("[lorawan] using saved session (no join needed)"));
    } else {
        lorawan::startJoin();
        if (!lorawan::waitForJoin(120000)) {
            Serial.println(F("[err] LoRaWAN join timed out"));
        }
    }

    const uint32_t nowUnix = lorawan::currentUnixTime();
    if (NIGHT_ONLY_UPLINKS && lorawan::hasNetworkTime() && !isWithinNightWindow(nowUnix)) {
        const uint8_t hourUtc = static_cast<uint8_t>((nowUnix / 3600UL) % 24UL);
        Serial.printf("[time] daytime quiet hours (UTC hour=%u), skipping uplink\n", hourUtc);
        if (g_oledOk) {
            display::sleep();
        }
    } else {
        if (NIGHT_ONLY_UPLINKS && !lorawan::hasNetworkTime()) {
            Serial.println(F("[time] UTC unknown, allowing bootstrap uplink"));
        }
        runMeasurementCycle();
    }

    if (g_oledOk) {
        delay(2000);
    }

    // Snapshot the session (incl. incremented frame counter) BEFORE sleep(),
    // which resets LMIC state.
    lorawan::saveNetworkTimeForSleep();
    lorawan::saveSession();
    lorawan::sleep();
    display::sleep();

    Serial.printf("[sleep] deep sleep for %llu min\n", SLEEP_MINUTES);
    Serial.flush();

    power::enterDeepSleep();
#endif
}

void loop() {
#if ADC_DIAG
    diagLoop();
    return;
#endif

#if TEST_MODE
    lorawan::poll();

    static uint32_t lastReportMs = 0;
    const uint32_t now = millis();
    if (now - lastReportMs >= TEST_REPORT_INTERVAL_MS) {
        lastReportMs = now;
        runMeasurementCycle();
    }
#endif
}
