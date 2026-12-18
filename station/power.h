#pragma once

#include <cstdint>

namespace station {

// Only a hint: no SSID, credentials or AP address in retained memory.
// ESP-IDF scans the other channels if it cannot find the network here.
inline uint8_t firstChannel(int channel) {
    return channel >= 1 && channel <= 13 ? uint8_t(channel) : 0;
}

struct CycleTimes {
    static constexpr uint32_t missing = UINT32_MAX;
    uint32_t wifi = missing;
    uint32_t mqtt = missing;
    uint32_t display = missing;
    uint32_t light = missing;

    // Publish the last completed cycle. The display is drawn AFTER Wi-Fi is
    // stopped, so reconnecting for these numbers would waste a second join.
    template<class Document> void report(Document& doc) const {
        if (wifi != missing) doc["previous_wifi_ms"] = wifi;
        if (mqtt != missing) doc["previous_mqtt_ms"] = mqtt;
        if (display != missing) doc["previous_display_ms"] = display;
        if (light != missing) doc["previous_light_ms"] = light;
    }
};

} // namespace station
