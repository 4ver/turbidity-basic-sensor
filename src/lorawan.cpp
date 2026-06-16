#include "lorawan.h"
#include "config.h"
#include "secrets.h"

#include <SPI.h>
#include <cstdio>
#include <cstring>

#include <esp_attr.h>

#include <lmic.h>
#include <hal/hal.h>
#include <arduino_lmic_hal_boards.h>

void os_getArtEui(u1_t* buf) { memcpy_P(buf, JOIN_EUI, 8); }
void os_getDevEui(u1_t* buf) { memcpy_P(buf, DEV_EUI, 8); }
void os_getDevKey(u1_t* buf) { memcpy_P(buf, APP_KEY, 16); }

namespace {
volatile bool g_joined = false;
volatile bool g_joinFailed = false;
volatile bool g_txComplete = false;

static const uint8_t kMaxPayload = MAX_FRAME_LEN;

// Persisted LoRaWAN session. RTC_DATA_ATTR survives deep sleep (but not a power
// cycle / reset), which is exactly the lifetime we want for OTAA resume.
struct LoraSession {
    uint32_t magic;
    uint32_t netid;
    uint32_t devaddr;
    uint8_t  nwkKey[16];
    uint8_t  artKey[16];
    uint32_t seqnoUp;
};

static const uint32_t kSessionMagic = 0x54550101;  // 'TU' + version
RTC_DATA_ATTR static LoraSession g_rtcSession;

// Apply the radio settings we want for every session (fresh or resumed).
void applyRadioSettings() {
    LMIC_setAdrMode(0);
    LMIC_setLinkCheckMode(0);
    LMIC_setDrTxpow(DR_SF9, LORA_TX_POWER_DBM);
}
}  // namespace

void onEvent(ev_t ev) {
    switch (ev) {
        case EV_JOINING:
            Serial.println(F("[lorawan] joining..."));
            break;
        case EV_JOINED:
            g_joined = true;
            g_joinFailed = false;
            Serial.println(F("[lorawan] joined"));
            LMIC_setLinkCheckMode(0);
            break;
        case EV_JOIN_FAILED:
            g_joinFailed = true;
            Serial.println(F("[lorawan] join failed — check secrets.h byte order"));
            break;
        case EV_TXSTART:
            Serial.println(F("[lorawan] TX start"));
            break;
        case EV_TXCOMPLETE:
            g_txComplete = true;
            Serial.println(F("[lorawan] TX complete"));
            break;
        case EV_RXCOMPLETE:
            Serial.println(F("[lorawan] RX complete"));
            break;
        case EV_LINK_DEAD:
            Serial.println(F("[lorawan] link dead"));
            break;
        case EV_LINK_ALIVE:
            Serial.println(F("[lorawan] link alive"));
            break;
        default:
            break;
    }
}

namespace lorawan {

static void buildPayload(const TurbidityReading& reading, float batteryVoltage,
                         uint8_t* buf, uint8_t* lenOut) {
    // snprintf returns the length it WOULD have written; clamp to the buffer so
    // a longer DEVICE_ID/extra fields can never overrun or send a half CSV.
    int len = snprintf(reinterpret_cast<char*>(buf), kMaxPayload,
                       "%s,%u,%u,%.2f", DEVICE_ID, reading.average,
                       reading.clarityPct, batteryVoltage);
    if (len < 0) {
        len = 0;
    }
    if (len > kMaxPayload - 1) {
        len = kMaxPayload - 1;  // snprintf already NUL-terminated within the buffer
    }
    *lenOut = static_cast<uint8_t>(len);
}

void begin() {
    SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_SS);

    if (!os_init_ex((const void*)Arduino_LMIC::GetPinmap_ThisBoard())) {
        Serial.println(F("[lorawan] HAL init failed"));
        return;
    }

    LMIC_reset();
    applyRadioSettings();

    g_joined = false;
    g_joinFailed = false;
    g_txComplete = false;
}

bool tryResume() {
    if (g_rtcSession.magic != kSessionMagic) {
        return false;
    }

    // Re-install the ABP-style session that OTAA negotiated on a previous boot.
    LMIC_setSession(g_rtcSession.netid, g_rtcSession.devaddr,
                    g_rtcSession.nwkKey, g_rtcSession.artKey);
    applyRadioSettings();
    LMIC.seqnoUp = g_rtcSession.seqnoUp;

    g_joined = true;
    g_joinFailed = false;
    g_txComplete = false;

    Serial.printf("[lorawan] resumed session (devaddr=%08X, fcnt=%lu)\n",
                  g_rtcSession.devaddr, (unsigned long)g_rtcSession.seqnoUp);
    return true;
}

void startJoin() {
    g_joined = false;
    g_joinFailed = false;
    g_txComplete = false;
    LMIC_startJoining();
}

void saveSession() {
    if (!g_joined) {
        g_rtcSession.magic = 0;  // invalidate; nothing worth resuming
        return;
    }

    g_rtcSession.magic = kSessionMagic;
    g_rtcSession.netid = LMIC.netid;
    g_rtcSession.devaddr = LMIC.devaddr;
    memcpy(g_rtcSession.nwkKey, LMIC.nwkKey, sizeof(g_rtcSession.nwkKey));
    memcpy(g_rtcSession.artKey, LMIC.artKey, sizeof(g_rtcSession.artKey));
    g_rtcSession.seqnoUp = LMIC.seqnoUp;
}

void poll() { os_runloop_once(); }

bool isJoined() { return g_joined; }

bool isJoining() { return !g_joined && !g_joinFailed; }

bool queueReading(const TurbidityReading& reading, float batteryVoltage) {
    if (!g_joined) {
        return false;
    }
    if (LMIC.opmode & OP_TXRXPEND) {
        return false;
    }

    uint8_t payload[kMaxPayload];
    uint8_t len = 0;
    buildPayload(reading, batteryVoltage, payload, &len);

    g_txComplete = false;
    const lmic_tx_error_t err = LMIC_setTxData2(1, payload, len, 0);
    return err == LMIC_ERROR_SUCCESS;
}

bool waitForTxComplete(uint32_t timeoutMs) {
    const uint32_t start = millis();
    while (!g_txComplete && (millis() - start) < timeoutMs) {
        poll();
        delay(1);
    }
    return g_txComplete;
}

bool waitForJoin(uint32_t timeoutMs) {
    const uint32_t start = millis();
    while (!g_joined && !g_joinFailed && (millis() - start) < timeoutMs) {
        poll();
        delay(1);
    }
    return g_joined;
}

void sleep() { LMIC_reset(); }

}  // namespace lorawan
