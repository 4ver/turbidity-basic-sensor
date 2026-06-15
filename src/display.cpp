#include "display.h"
#include "config.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {
// TTGO V2.1.6: do NOT pass GPIO16 as the library reset pin — manual reset only.
// Passing it causes a watchdog boot loop (see lnlp/LMIC-node#54).
Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
}

namespace display {

bool begin() {
    // Do NOT touch GPIO16 on TTGO V2.1.6 — it triggers a watchdog boot loop on
    // many boards (lnlp/LMIC-node#54). V2.0/V2.1 use no software reset pin.
    Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
    Wire.setTimeOut(500);

    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR, false, false)) {
        return false;
    }

    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 0);
    oled.println(F("Turbidity Sensor"));
    oled.println(DEVICE_ID);
    oled.display();
    return true;
}

void showStatus(const TurbidityReading& reading, float batteryVoltage, bool txOk) {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setCursor(0, 0);

    oled.print(F("Raw:  "));
    oled.println(reading.raw);

    oled.print(F("Avg:  "));
    oled.println(reading.average);

    oled.print(F("Clear:"));
    oled.print(reading.clarityPct);
    oled.println(F("%"));

    oled.print(F("Vbat: "));
    oled.print(batteryVoltage, 2);
    oled.println(F("V"));

    oled.print(F("LW:   "));
    oled.println(txOk ? F("TX OK") : F("TX FAIL"));

    oled.display();
}

void sleep() {
    oled.clearDisplay();
    oled.display();
    // Send the panel into its ~10uA sleep mode.
    oled.ssd1306_command(SSD1306_DISPLAYOFF);
}

}  // namespace display
