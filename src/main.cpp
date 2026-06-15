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

static bool runMeasurementCycle() {
    TurbidityReading reading = sensor::read();
    float vbat = sensor::readBatteryVoltage();

    Serial.printf("[meas] raw=%u avg=%u clarity=%u%% vbat=%.2fV\n",
                  reading.raw, reading.average, reading.clarityPct, vbat);

    bool txOk = false;
    if (lorawan::isJoined()) {
        if (lorawan::queueReading(reading, vbat)) {
            txOk = lorawan::waitForTxComplete(30000);
        }
    } else if (lorawan::isJoining()) {
        Serial.println(F("[lorawan] waiting for join..."));
    } else {
        Serial.println(F("[lorawan] not joined"));
    }

    Serial.println(txOk ? F("[lorawan] uplink OK") : F("[lorawan] uplink FAIL"));

    if (g_oledOk) {
        display::showStatus(reading, vbat, txOk);
    }

    return txOk;
}

void setup() {
    Serial.begin(115200);
    delay(50);
    Serial.println();

#if TEST_MODE
    Serial.println(F("[boot] TEST MODE — LoRaWAN continuous reporting"));
#else
    Serial.println(F("[boot] Turbidity sensor waking..."));
#endif

    sensor::begin();

    g_oledOk = display::begin();
    if (!g_oledOk) {
        Serial.println(F("[warn] OLED not detected (continuing headless)"));
    }

    lorawan::begin();

#if !TEST_MODE
    if (!lorawan::waitForJoin(120000)) {
        Serial.println(F("[err] LoRaWAN join timed out"));
    }

    runMeasurementCycle();

    if (g_oledOk) {
        delay(2000);
    }

    lorawan::sleep();
    display::sleep();

    Serial.printf("[sleep] deep sleep for %llu min\n", SLEEP_MINUTES);
    Serial.flush();

    power::enterDeepSleep();
#endif
}

void loop() {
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
