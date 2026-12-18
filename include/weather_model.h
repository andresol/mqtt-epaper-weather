#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

namespace weather_panel {

constexpr int16_t MISSING = -32768;
constexpr int64_t CLOCK_MIN = 1700000000;
constexpr int64_t CURRENT_MAX_AGE = 3600;
constexpr int64_t FORECAST_CACHE_MAX_AGE = 6 * 3600;

struct SourceAge {
    int64_t generated = 0;
    int64_t expires = 0;
    bool restored = false;
};

struct Day {
    char day[8] = {};
    int16_t low = MISSING, high = MISSING, rain = MISSING;
};

struct Model {
    bool available = false;
    // The replay cursor is not evidence of fresh weather content.
    int64_t received = 0;
    int64_t generated = 0, expires = 0, reported = 0, start = 0;
    SourceAge currentAge, hoursAge, daysAge;
    char place[25] = "";
    char date[11] = {}, graphDate[11] = {};
    char dateLabel[25] = {}, stamp[6] = "--:--", condition[24] = "unknown";
    int16_t temperature = MISSING, wind = MISSING;
    int16_t todayLow = MISSING, todayHigh = MISSING;
    std::array<int16_t, 25> temperatures;
    std::array<int16_t, 24> rain;
    char labels[5][3] = {};
    std::array<Day, 3> days;

    Model() {
        temperatures.fill(MISSING);
        rain.fill(MISSING);
    }
};

static_assert(std::is_trivially_copyable<Model>::value,
              "Weather queue snapshot owns no strings/pointers");

inline bool hasHours(const Model& m) {
    const auto known = [](int16_t n) { return n != MISSING; };
    return std::any_of(m.temperatures.begin(), m.temperatures.end(), known) ||
           std::any_of(m.rain.begin(), m.rain.end(), known);
}

inline bool hasDays(const Model& m) {
    if (m.todayLow != MISSING || m.todayHigh != MISSING) return true;
    for (const auto& day : m.days)
        if (day.low != MISSING || day.high != MISSING || day.rain != MISSING)
            return true;
    return false;
}

inline bool sectionFresh(const SourceAge& age, int64_t received, int64_t now) {
    return now >= CLOCK_MIN && age.generated >= CLOCK_MIN &&
           age.generated <= now + 60 && age.generated == received &&
           now < age.expires && !age.restored;
}

inline bool currentFresh(const Model& m, int64_t now) {
    return m.temperature != MISSING && m.reported >= CLOCK_MIN &&
           m.reported <= now + 60 && now - m.reported <= CURRENT_MAX_AGE &&
           sectionFresh(m.currentAge, m.received, now);
}

inline bool hoursFresh(const Model& m, int64_t now) {
    return hasHours(m) && sectionFresh(m.hoursAge, m.received, now);
}

inline bool fresh(const Model& m, int64_t now, const char* date) {
    if (!m.available || std::string(m.date) != date) return false;
    if (m.temperature != MISSING && !currentFresh(m, now)) return false;
    if (hasHours(m) && !hoursFresh(m, now)) return false;
    if (hasDays(m) && !sectionFresh(m.daysAge, m.received, now)) return false;
    return now >= CLOCK_MIN;
}

inline bool expired(const SourceAge& age, int64_t now) {
    return age.generated && (age.generated > now + 60 ||
                            now - age.generated >= FORECAST_CACHE_MAX_AGE);
}

inline bool prune(Model& m, int64_t now, const char* localDate) {
    if (now < CLOCK_MIN) return false;
    bool changed = false;
    if (expired(m.currentAge, now)) {
        changed = true;
        m.temperature = m.wind = MISSING;
        m.reported = 0;
        std::strcpy(m.stamp, "--:--");
        m.currentAge = SourceAge{};
    }
    if (expired(m.hoursAge, now)) {
        changed = true;
        m.temperatures.fill(MISSING);
        m.rain.fill(MISSING);
        m.start = 0;
        m.hoursAge = SourceAge{};
    }
    if (expired(m.daysAge, now) || std::string(m.date) != localDate) {
        changed = changed || hasDays(m);
        m.todayLow = m.todayHigh = MISSING;
        m.days = {};
        m.daysAge = SourceAge{};
    }
    m.available = m.temperature != MISSING || hasHours(m) || hasDays(m);
    return changed;
}

inline void merge(Model& retained, const Model& incoming, int64_t now) {
    // Never reuse another location's forecast or relabel yesterday's daily data.
    if (std::strcmp(retained.place, incoming.place) != 0) retained = Model{};
    prune(retained, now, incoming.date);
    const SourceAge age{incoming.generated, incoming.expires, false};
    if (incoming.temperature != MISSING) {
        retained.temperature = incoming.temperature;
        retained.wind = incoming.wind;
        retained.reported = incoming.reported;
        std::memcpy(retained.stamp, incoming.stamp, sizeof retained.stamp);
        std::memcpy(retained.condition, incoming.condition, sizeof retained.condition);
        retained.currentAge = age;
    }
    if (hasHours(incoming)) {
        retained.temperatures = incoming.temperatures;
        retained.rain = incoming.rain;
        retained.start = incoming.start;
        std::memcpy(retained.labels, incoming.labels, sizeof retained.labels);
        std::memcpy(retained.graphDate, incoming.date, sizeof retained.graphDate);
        retained.hoursAge = age;
    }
    if (hasDays(incoming)) {
        retained.todayLow = incoming.todayLow;
        retained.todayHigh = incoming.todayHigh;
        retained.days = incoming.days;
        retained.daysAge = age;
    }
    retained.received = incoming.generated;
    retained.generated = std::max({retained.currentAge.generated,
                                   retained.hoursAge.generated, retained.daysAge.generated});
    retained.expires = std::max({retained.currentAge.expires,
                                 retained.hoursAge.expires, retained.daysAge.expires});
    std::memcpy(retained.place, incoming.place, sizeof retained.place);
    std::memcpy(retained.date, incoming.date, sizeof retained.date);
    std::memcpy(retained.dateLabel, incoming.dateLabel, sizeof retained.dateLabel);
    retained.available = retained.temperature != MISSING || hasHours(retained) || hasDays(retained);
}

} // namespace weather_panel
