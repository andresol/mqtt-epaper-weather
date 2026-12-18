#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <SPI.h>
#include <esp_sleep.h>
#include <GxEPD2_3C.h>
#include <gdey3c/GxEPD2_420c_GDEY042Z98.h>
#include "view.h"
#include "panel_power.h"

namespace station {

inline constexpr int BATTERY = 3;
inline constexpr int USER = 45;
inline constexpr int BOOT = 0;

inline int measure() {
    digitalWrite(DIVIDER, HIGH);
    delay(25);
    analogReadMilliVolts(BATTERY);
    panel_battery::Samples samples{};
    for (auto& sample : samples) {
        delay(2);
        sample = analogReadMilliVolts(BATTERY);
    }
    digitalWrite(DIVIDER, LOW);
    return panel_battery::evaluate(samples, millis(), {}).millivolts;
}

inline Plan checkBattery(bool locked) {
    pinMode(DIVIDER, OUTPUT);
    digitalWrite(DIVIDER, LOW);
    analogSetPinAttenuation(BATTERY, ADC_11db);
    std::array<int, 3> readings{};
    for (auto& sample : readings) {
        sample = measure();
        delay(25);
    }
    return plan(readings, locked);
}

using Panel = GxEPD2_3C<GxEPD2_420c_GDEY042Z98, 300>;
inline Panel display(GxEPD2_420c_GDEY042Z98(46, 4, 5, PANEL_BUSY));

inline void startPanelWait(bool radioOff) {
    panelNap = {};
    if (!radioOff) return;
    // Keep control lines and the BUSY input at their working levels during
    // light sleep. No pad hold here: SPI must resume after the callback.
    for (auto pin : {GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_4, GPIO_NUM_5, PANEL_BUSY, GPIO_NUM_46})
        if (gpio_sleep_sel_dis(pin) != ESP_OK) return;
    display.epd2.setBusyCallback(waitForPanel);
}

inline uint32_t finishPanelWait() {
    display.epd2.setBusyCallback(nullptr);
    return panelNap.sleptUs / 1000;
}

struct Canvas {
    void clear(gfx_epd::Color) { display.fillScreen(GxEPD_WHITE); }
    void pixel(int x, int y, gfx_epd::Color color) {
        display.drawPixel(x, y, color == gfx_epd::White ? GxEPD_WHITE :
                                  color == gfx_epd::Red ? GxEPD_RED : GxEPD_BLACK);
    }
};

template<class Render> void paint(Render render) {
    static bool initialized = false;
    if (!initialized) {
        SPI.begin(2, -1, 1, 46);
        display.init(0, true, 2, false);
        display.setRotation(0);
        display.epd2.selectFastFullUpdate(false);
        initialized = true;
    }
    display.setFullWindow();
    display.firstPage();
    Canvas canvas;
    do {
        render(canvas);
    } while (display.nextPage());
    display.hibernate();
}

inline void notice(const std::string& title, const std::string& line, const std::string& hint) {
    paint([&](Canvas& c) { message(c, title, line, hint); });
}

// No GPIO, USB, ULP or timer wake at the stop threshold. A reset is needed.
// Never use GPIO45 as a deep-sleep wake source on the ESP32-S3.
[[noreturn]] inline void rest(uint32_t interval) {
    parkBoard();
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (interval && esp_sleep_enable_timer_wakeup(sleepUs(interval, millis())) != ESP_OK)
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_deep_sleep_start();
    for (;;) delay(1000);
}

} // namespace station
