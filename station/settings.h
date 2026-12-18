#pragma once
#include <Preferences.h>
#include "profile.h"

namespace station {

// RTC_DATA_ATTR can be lost on RESET. Write only on the two transitions,
// never once per cycle. No flash write is attempted in the quiet state.
inline bool chargeLock() {
    Preferences nvs;
    if (!nvs.begin("epaper-wx-v1", true)) return false;
    const bool locked = nvs.getBool("charge", false);
    nvs.end();
    return locked;
}

inline bool setChargeLock(bool enabled) {
    Preferences nvs;
    if (!nvs.begin("epaper-wx-v1", false)) return false;
    const bool ok = nvs.putBool("charge", enabled) != 0;
    nvs.end();
    return ok;
}

inline Settings load() {
    Preferences nvs;
    Settings settings;
    // Do not write a default to flash. Preserve user-selected endpoints.
    if (!nvs.begin("epaper-wx-v1", true)) return Settings{};
    if (!nvs.isKey("profile")) {
        nvs.end();
        return Settings{};
    }
    const auto bytes = nvs.getBytesLength("profile");
    const bool ok = (bytes == V1_BYTES || bytes == sizeof(settings)) &&
                    nvs.getBytes("profile", &settings, bytes) == bytes;
    nvs.end();
    return ok && restoreProfile(settings, bytes) ? settings : Settings{};
}

inline bool save(const Settings& value) {
    Preferences nvs;
    if (!value.valid() || !nvs.begin("epaper-wx-v1", false)) return false;
    const bool ok = nvs.putBytes("profile", &value, sizeof(value)) == sizeof(value);
    nvs.end();
    return ok;
}

inline bool connectStation(const Settings& s, uint8_t channel) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.setHostname("epd-weather");
    if (s.address[0]) {
        IPAddress ip, gateway;
        if (!ip.fromString(s.address) || !gateway.fromString(s.gateway) ||
            !WiFi.config(ip, gateway, IPAddress(255,255,255,0), gateway)) return false;
    }
    // A starting channel, not a BSSID lock. Keep all-channel fallback.
    WiFi.setScanMethod(WIFI_FAST_SCAN);
    WiFi.begin(s.ssid, s.pass, channel);
    return true;
}

} // namespace station
