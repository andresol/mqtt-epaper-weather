#pragma once

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_timer.h>
#include "power.h"

namespace station {

// RockBase NM-EPD-420 V1.0, active high. Do not switch the charger,
// SD bus or EPD supply. The battery divider is still pulsed for readings.
inline constexpr int DIVIDER = 43;
inline constexpr gpio_num_t PANEL_BUSY = GPIO_NUM_6;
inline constexpr gpio_num_t gates[] = {
    GPIO_NUM_40,  // AHT20 TEMP_VCTL (indoor data comes from MQTT)
    GPIO_NUM_41,  // PA_CTRL
    GPIO_NUM_44,  // audio codec AU_VCTL
    GPIO_NUM_47,  // optional LoRa, also wired to the LED input
    GPIO_NUM_43,  // BAT_ADC_VCTL
};

inline void prepareBoard() {
    // Preload LOW before releasing the previous deep sleep's pad holds.
    for (auto pin : gates) {
        gpio_set_level(pin, 0);
        pinMode(pin, OUTPUT);
        gpio_hold_dis(pin);
        gpio_set_level(pin, 0);
        gpio_sleep_sel_dis(pin);
    }
    gpio_deep_sleep_hold_dis();
}

inline void parkBoard() {
    for (auto pin : gates) {
        gpio_set_level(pin, 0);
        gpio_hold_en(pin);
    }
    gpio_deep_sleep_hold_en();
}

// The tri-colour panel keeps working while BUSY is HIGH. GxEPD2 checks
// the pin again after each callback and keeps its own 25-second timeout.
// No SPI access in the callback. Only installed *after* shutdown of Wi-Fi.
struct PanelNap {
    static constexpr uint32_t sliceUs = 400000;
    static constexpr unsigned maxSlices = 60;
    unsigned attempts = 0;
    uint32_t sleptUs = 0;
    bool fallback = false;

    void wait() {
        if (fallback || attempts >= maxSlices) {
            delay(1);
            return;
        }
        if (!digitalRead(PANEL_BUSY)) return;
        ++attempts;
        // Wake on completion, or on a short timer if the signal is lost.
        // No sleep is attempted unless BOTH wake sources are available.
        const bool pin = gpio_wakeup_enable(PANEL_BUSY, GPIO_INTR_LOW_LEVEL) == ESP_OK;
        const bool wake = pin && esp_sleep_enable_gpio_wakeup() == ESP_OK;
        const bool timer = wake && esp_sleep_enable_timer_wakeup(sliceUs) == ESP_OK;
        bool ok = timer;
        if (timer && digitalRead(PANEL_BUSY)) {
            const int64_t before = esp_timer_get_time();
            ok = esp_light_sleep_start() == ESP_OK;
            const int64_t elapsed = esp_timer_get_time() - before;
            if (ok && elapsed > 0 && elapsed <= 2 * sliceUs)
                sleptUs += uint32_t(elapsed);
            else
                ok = false;
        }
        // Cleanup before returning to the driver, even on a rejected nap.
        if (pin && gpio_wakeup_disable(PANEL_BUSY) != ESP_OK) ok = false;
        if (esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL) != ESP_OK) ok = false;
        if (!ok) fallback = true;
        // Let the idle task run between slices even with a stuck BUSY.
        delay(1);
    }
};

inline PanelNap panelNap;
inline void waitForPanel(const void*) {
    panelNap.wait();
}

} // namespace station
