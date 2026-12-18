#pragma once

#include <cmath>
#include "policy.h"

namespace station {

// Persist in RTC memory across timed sleeps, not in flash. Estimate only from
// steady, normal cycles, not from setup/OTA sessions or a charging rebound.
struct History {
    int64_t begin;
    int64_t last;
    int firstPercent;
    int lowestMv;
    int samples;
    int daysTenths;    // negative: not enough usable evidence
};

inline void observe(History& data, const Plan& p, int64_t now, bool normal) {
    data.daysTenths = -1;
    if (!normal || now < 1700000000 || p.action != Action::Weather) {
        data = {0,0,0,0,0,-1};
        return;
    }
    if (!data.begin || now <= data.last || now-data.last > (p.seconds >= 24*HOUR ? 28 : 16)*HOUR ||
        p.mv >= data.lowestMv + 60 || p.percent > data.firstPercent + 5) {
        data = {now,now,p.percent,p.mv,1,-1};
        return;
    }
    if (now - data.last < 9*HOUR) return;
    data.last = now;
    data.lowestMv = std::min(data.lowestMv,p.mv);
    ++data.samples;
    const auto span = now - data.begin;
    const int drop = data.firstPercent - p.percent;
    if (span < 48*HOUR || data.samples < 3 || drop < 10) return;
    // Same average use until the 10% stop. Deliberately don't assume that
    // future slower intervals guarantee extra runtime.
    const double remaining = (p.percent - 10) * (span / 86400.0) / drop;
    if (remaining >= 0 && remaining < 366)
        data.daysTenths = int(std::lround(10*remaining));
}

} // namespace station
