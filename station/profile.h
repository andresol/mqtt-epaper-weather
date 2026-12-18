#pragma once

#include "setup_policy.h"
#include "language.h"
#include <cstddef>
#include <cstring>

namespace station {

inline bool clean(const std::string& s) {
    return !s.empty() && !setup_panel::hasControl(s) &&
           s.front() != ' ' && s.back() != ' ';
}

inline bool hostName(const std::string& s) {
    return clean(s) && s.size() <= 64 && s.find("..") == std::string::npos &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")
               == std::string::npos;
}

inline bool validTopic(const std::string& t) {
    return clean(t) && t.size() <= 128 && t.find_first_of("+#") == std::string::npos;
}

inline std::string statusTopic(const std::string& topic, const std::string& id) {
    return topic + "/status/" + id;
}

struct Settings {
    uint32_t version = 2;
    char ssid[33]{}, pass[64]{};
    char user[65]{}, secret[65]{};
    char broker[65]{}, topic[129]{}, label[49]{};
    char zone[65] = "CET-1CEST,M3.5.0,M10.5.0/3";
    char ntp[65] = "pool.ntp.org";
    char address[16]{}, gateway[16]{};
    uint16_t port = 1883;
    uint8_t auth = 0;   // 0 port check, 1 anonymous, 2 dedicated credentials
    uint8_t report = 0;

    Language language = Language::English;

    bool valid() const {
        if (language != Language::English && language != Language::Norwegian)
            return false;
        if (version != 2 || ssid[32] || pass[63] || user[64] || secret[64] ||
            broker[64] || topic[128] || label[48] || zone[64] || ntp[64] ||
            address[15] || gateway[15] || report > 1 || auth > 2)
            return false;
        if (!setup_panel::validNetwork(ssid, pass))
            return false;
        if (!hostName(broker) || !port || !validTopic(topic) || !clean(label) ||
            !clean(zone) || (ntp[0] && !hostName(ntp)) || bool(address[0]) != bool(gateway[0]))
            return false;
        if (auth == 2) return setup_panel::validMqtt(broker, user, secret, port);
        return !user[0] && !secret[0];
    }
};

// v1 ended just before the language field. Migrate in RAM only: a wake
// never rewrites Wi-Fi or MQTT settings. The next explicit Save persists v2.
inline constexpr size_t V1_BYTES = offsetof(Settings, language);
static_assert(V1_BYTES == 640, "Keep the original profile layout");

inline bool restoreProfile(Settings& settings, size_t bytes) {
    if (bytes == V1_BYTES && settings.version == 1) {
        settings.version = 2;
        settings.language = Language::Norwegian;
    } else if (bytes != sizeof(Settings) || settings.version != 2) {
        return false;
    }
    return settings.valid();
}

} // namespace station
