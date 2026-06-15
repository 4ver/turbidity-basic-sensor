#include "power.h"
#include "config.h"

#include <esp_sleep.h>

namespace power {

void enterDeepSleep() {
    // Drive the SPI/control lines that feed external silicon to a defined LOW so
    // nothing is left floating (and quietly drawing current) while we sleep.
    const uint8_t idlePins[] = {
        PIN_LORA_SS, PIN_LORA_RST, PIN_LORA_SCK, PIN_LORA_MOSI,
    };
    for (uint8_t pin : idlePins) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }

    // The turbidity sensor is powered from the fixed 3V3 rail, so we can't cut
    // its supply via GPIO. Float its signal pin so the input buffer doesn't
    // sink current through the sensor during sleep.
    pinMode(PIN_TURBIDITY_ADC, INPUT);

    // Only the RTC timer wakes us; everything else (RTC peripherals, etc.) is
    // allowed to power down for the lowest possible sleep current.
    esp_sleep_enable_timer_wakeup(SLEEP_DURATION_US);

    // Point of no return: the chip cuts power to the main cores here and will
    // reboot through setup() in SLEEP_MINUTES minutes.
    esp_deep_sleep_start();
}

}  // namespace power
