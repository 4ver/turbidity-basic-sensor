#pragma once

namespace power {
// Park GPIOs, configure the RTC timer wakeup, and enter deep sleep. Does not
// return: the ESP32 reboots through setup() when the timer fires.
void enterDeepSleep();
}  // namespace power
