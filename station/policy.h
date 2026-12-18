#pragma once

#include "battery.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <string>

namespace station {

// One release number for the weather view, setup page and MQTT.
#define STATION_RELEASE_NUMBER "0.1.0"
inline constexpr char VERSION[] = STATION_RELEASE_NUMBER "-mqtt";
inline constexpr char VERSION_LABEL[] = "v" STATION_RELEASE_NUMBER;
inline constexpr uint32_t SETUP_MINUTES = 5;
inline constexpr uint32_t SETUP_MS = SETUP_MINUTES * 60U * 1000U;

inline bool setupOpen(uint32_t start, uint32_t now) {
    return now - start < SETUP_MS;
}

// Temporary Wi-Fi only. Preserve leading zeroes for an eight-character
// passphrase. Reject the partial range to give all codes equal probability.
template<class RandomWord>
std::string setupCode(RandomWord next) {
    constexpr uint32_t count = 100000000U;
    constexpr uint32_t limit = (UINT32_MAX / count) * count;
    uint32_t word;
    do {
        word = next();
    } while (word >= limit);
    char digits[9];
    std::snprintf(digits, sizeof digits, "%08lu", static_cast<unsigned long>(word % count));
    return digits;
}

inline constexpr uint32_t HOUR = 3600;
inline constexpr uint32_t RADIO_MS = 15000;

// A sleeping client may need time for its route to become usable. Keep a
// small budget for MQTT/receive and never loop indefinitely on an outage.
template<class Elapsed, class Dial, class Pause>
bool connectWithRetry(Elapsed elapsed, Dial dial, Pause pause) {
    constexpr uint32_t reserve = 1800;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        const uint32_t used = elapsed();
        if (used >= RADIO_MS - reserve) return false;
        const uint32_t budget = RADIO_MS - reserve - used;
        if (dial(std::min<uint32_t>(3500, budget))) return true;
        if (!attempt && elapsed() < RADIO_MS - reserve - 350) pause(350);
    }
    return false;
}

// Not a cell protection IC. Use the same coarse estimate as the display.
// A low or uncertain reading must never lead to a connection retry loop.
enum class Result : uint8_t { Unknown, Setup, Wifi, Port, NeedsUser, Clock, Login, Packet, Weather, Dns, Handshake };

inline bool redraw(Result previous, Result current, bool timer, int step) {
    return current == Result::Weather || !timer || step != 0 || previous != current;
}

enum class Action { Quiet, Charge, Weather };

struct Plan {
    Action action = Action::Quiet;
    int percent = -1;
    int mv = 0;
    uint32_t seconds = 0;
};

inline Plan plan(std::array<int, 3> mv, bool locked = false) {
    std::sort(mv.begin(), mv.end());
    // Require three clean ADC bursts before loading the cell. On a very
    // low cell even an e-paper update could cause a brownout.
    if (mv[0] < 3450 || mv[2] > 4300 || mv[2] - mv[0] > 90) return {};
    const int level = panel_battery::estimatedPercent(mv[1]);
    if (level <= 10 || (locked && level < 25))
        return {Action::Charge, level, mv[1], 0};
    const uint32_t hours = level <= 30 ? 24 : 12;
    return {Action::Weather, level, mv[1], hours * HOUR};
}

// Alarm in local civil time, also during DST changes. Skip a slot when
// the RTC woke up slightly early; never wake twice for the same forecast.
inline uint32_t scheduledSeconds(const Plan& p, time_t now, uint32_t activeMs) {
    if (p.action != Action::Weather) return 0;
    if (now < 1700000000) return p.seconds;
    struct tm local{};
    if (!localtime_r(&now,&local)) return p.seconds;
    for (int day=0; day<=1; ++day) {
        for (int hour : {7,19}) {
            if (hour == 19 && p.seconds >= 24*HOUR) continue;
            auto next = local;
            next.tm_mday += day;
            next.tm_hour = hour;
            next.tm_min = next.tm_sec = 0;
            next.tm_isdst = -1;
            const time_t candidate = mktime(&next);
            if (candidate > now + 1800 && candidate <= now + 26*HOUR)
                return uint32_t(candidate-now) + activeMs/1000;
        }
    }
    return p.seconds;
}

inline uint64_t sleepUs(uint32_t interval, uint32_t activeMs) {
    if (!interval) return 0;
    const uint64_t total = uint64_t(interval) * 1000;
    if (total <= activeMs + 1000ULL) return uint64_t(interval) * 1000000ULL;
    return (total - activeMs) * 1000ULL;
}

} // namespace station
