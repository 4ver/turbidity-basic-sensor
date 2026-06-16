#pragma once

// MCCI LMIC project configuration — EU868 Class A node on SX1276 (TTGO LoRa32 V2.1.6).
// Region/radio are also set via build_flags in platformio.ini.

#define CFG_eu868 1
#define CFG_sx1276_radio 1

#define DISABLE_PING 1
#define DISABLE_BEACONS 1
#define DISABLE_CLASS_B 1

#define LMIC_LORAWAN_SPEC_VERSION LMIC_LORAWAN_SPEC_VERSION_1_0_3

// Trim unused EU868 channels to save flash (TTN sub-band 1–5 covers typical gateways).
#define LMIC_ENABLE_arbitrary_clock_error 1

// Enable LoRaWAN DeviceTimeReq/Ans so the node can learn wall-clock time from
// the network and persist it across deep sleep without extra RTC hardware.
#define LMIC_ENABLE_DeviceTimeReq 1
