#pragma once

#include <ArduinoJson.h>
#include <cmath>
#include <ctime>
#include <string>
#include "weather_model.h"
#include "language.h"

namespace station {

inline constexpr int16_t NONE = weather_panel::MISSING;

struct Snapshot {
    weather_panel::Model graph;
    int64_t published = 0;
    int64_t observed = 0;
    int64_t indoorAt = 0;
    int64_t sun = 0;
    bool setting = false;
    bool clockKnown = false;
    bool estimated = false;
    std::string place;
    std::string source;
    std::string condition;
    int16_t measured = NONE;
    int16_t inside = NONE;
    int16_t feels = NONE;
    int16_t wind = NONE;
    int16_t high = NONE;
    int16_t low = NONE;
    int16_t gust = NONE;
    int16_t rainTotal = NONE;
};

inline bool recent(int64_t at, int64_t now, int allowed) {
    return at >= weather_panel::CLOCK_MIN && at <= now + 30 && now - at <= allowed;
}

inline std::string localStamp(time_t epoch, const char* format) {
    struct tm local{};
    char result[32]{};
    if (!localtime_r(&epoch, &local)) return "--";
    return strftime(result, sizeof result, format, &local) ? result : "--";
}

inline int16_t tenths(JsonVariantConst v, float lo, float hi, float factor = 1) {
    if (v.is<bool>() || !v.is<float>()) return NONE;
    const float n = v.as<float>();
    if (!std::isfinite(n) || n < lo || n > hi) return NONE;
    return int16_t(std::lround(n * 10.0f * factor));
}

// Wind chill, not a heat index. V is 10 m wind speed in km/h.
// Use the Canadian low-wind formula only at/below freezing.
inline int16_t windChill(int16_t temp, int16_t wind) {
    if (temp == NONE || wind == NONE || wind < 0 || temp > 100) return NONE;
    const double t = temp / 10.0;
    const double v = wind * 0.36;
    if (v < 5 && t > 0) return temp;
    const double factor = std::pow(v, 0.16);
    const double chill = v < 5 ? t + (-1.59 + 0.1345*t) * v / 5.0
        : 13.12 + 0.6215*t - 11.37*factor + 0.3965*t*factor;
    return int16_t(std::lround(10 * std::min(t, chill)));
}

inline std::string rainWindow(const Snapshot& s) {
    const auto& g = s.graph;
    if (!g.start) return tr("Nedbør ukjent", "Precip. unknown");
    for (int i = 0; i < 24; ++i) {
        const auto at = g.start + 3600 * i;
        if (at + 3600 <= s.published) continue;
        const int rain = g.rain[i];
        if (rain == NONE) return tr("Nedbør ukjent", "Precip. unknown");
        if (rain > 0)
            return tr("Nedbør ", "Precip. ") + localStamp(at, "%H") + "–" + localStamp(at+3600, "%H");
    }
    return tr("Opphold i varselet", "Dry forecast");
}

// Only accept a complete hourly time axis. Missing values create gaps, never
// rain-free hours or a false 24-hour total. Work in UTC across DST transitions.
inline void readGraph(JsonVariantConst f, int64_t now, Snapshot& data) {
    const int64_t produced = f["forecast_at"] | (f["ts"] | int64_t(0));
    if (!recent(produced, now, 7200)) return;
    const auto hours = f["hours"].as<JsonArrayConst>();
    if (hours.size() != 24) return;
    const int64_t start = hours[0][0] | int64_t(0);
    if (start % 3600 || start < now - 3600 || start > now + 3600) return;
    for (int i = 0; i < 24; ++i)
        if (!hours[i].is<JsonArrayConst>() || hours[i].size() != 4 || hours[i][0] != start + i * 3600) return;

    auto& g = data.graph;
    g.start = start;
    int total = 0, gust = 0, lo = 601, hi = -801;
    bool rainOk = true, gustOk = true, tempsOk = true;
    for (int i = 0; i < 24; ++i) {
        const auto h = hours[i];
        const int t = tenths(h[1], -80, 60);
        const int rain = tenths(h[2], 0, 200);
        const int wind = tenths(h[3], 0, 125);
        g.temperatures[i] = t;
        g.rain[i] = rain;
        if (t == NONE) tempsOk = false;
        else {
            lo = std::min(lo, t);
            hi = std::max(hi, t);
        }
        if (wind == NONE) gustOk = false;
        else gust = std::max(gust, wind);
        if (rain == NONE) rainOk = false;
        else total += rain;
    }
    if (tempsOk) {
        data.low = lo;
        data.high = hi;
    }
    if (rainOk && total <= 30000) data.rainTotal = total;
    if (gustOk) data.gust = gust;
    for (int i = 0; i <= 4; ++i) {
        const auto hour = localStamp(start + 21600 * i, "%H");
        std::memcpy(g.labels[i], hour.c_str(), 3);
    }
}

inline bool decode(const uint8_t* bytes, size_t length, int64_t now, Snapshot& out) {
    if (length == 0 || length > 8192) return false;
    JsonDocument doc;
    if (deserializeJson(doc, bytes, length, DeserializationOption::NestingLimit(6)))
        return false;
    const int64_t ts = doc["ts"] | int64_t(0);
    if (doc["v"] != 1 || ts < weather_panel::CLOCK_MIN || ts > 2147483647) return false;
    Snapshot s;
    s.clockKnown = now >= weather_panel::CLOCK_MIN;
    // No network time? The timestamp remains the publisher's, never claim
    // a retained snapshot is live. Its age warning is mandatory in the view.
    if (!s.clockKnown) now = ts;
    if (!recent(ts, now, 5400)) return false;
    s.published = ts;
    const char* source = doc["source"] | "MQTT";
    if (std::strlen(source) <= 48) s.source = source;
    s.estimated = doc["estimated"] | false;
    s.observed = doc["observed_at"] | ts;
    if (recent(s.observed, now, 5400))
        s.measured = tenths(doc["temperature_c"], -80, 60);
    if (recent(doc["wind_at"] | ts, now, 7200)) {
        s.wind = tenths(doc["wind_ms"], 0, 125);
        const char* kind = doc["condition"] | "unknown";
        if (std::strlen(kind) < 24) s.condition = kind;
    }
    s.indoorAt = doc["indoor_at"] | int64_t(0);
    if (recent(s.indoorAt, now, 3600))
        s.inside = tenths(doc["indoor_c"], -40, 60);
    if (s.measured != NONE) {
        s.feels = tenths(doc["feels_c"], -120, 75);
        if (s.feels == NONE) s.feels = windChill(s.measured, s.wind);
    }
    const int64_t event = doc["solar_at"] | int64_t(0);
    if (event > now && event - now <= 86400 && doc["setting"].is<bool>()) {
        s.sun = event;
        s.setting = doc["setting"].as<bool>();
    }
    readGraph(doc.as<JsonVariantConst>(), now, s);
    if (s.measured == NONE && !weather_panel::hasHours(s.graph)) return false;
    out = s;
    return true;
}

} // namespace station
