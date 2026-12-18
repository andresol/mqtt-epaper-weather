#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace panel_battery {

// NM-EPD-420, one nominal 3.7 V Li-ion/LiPo cell. This is a voltage
// indicator, not a fuel gauge, charger detector or power-management policy.
inline constexpr uint32_t PERIOD_MS = 60000;
inline constexpr uint32_t EXPIRE_MS = 150000;
inline constexpr int LOW_PERCENT = 20;
inline constexpr int UNKNOWN = -1;

struct Reading {
    uint32_t at = 0;
    uint16_t millivolts = 0;
    int16_t percent = UNKNOWN;

    bool valid() const { return millivolts != 0 && percent >= 0; }

    Reading current(uint32_t now) const {
        return now - at < EXPIRE_MS ? *this : Reading{};
    }
};

// Preliminary curve, intentionally coarse. Never infer runtime from mAh;
// load, temperature, charging and the actual cell all affect its voltage.
inline int estimatedPercent(int mv, int previous = UNKNOWN) {
    if (mv < 2800 || mv > 4300) return UNKNOWN;
    struct Point { int voltage, percent; };
    constexpr Point curve[] = {
        {3200, 0}, {3500, 5}, {3600, 10}, {3700, 25}, {3800, 45},
        {3900, 65}, {4000, 80}, {4100, 90}, {4200, 100},
    };
    if (mv <= curve[0].voltage) return 0;
    Point left = curve[0];
    for (const auto right : curve) {
        if (mv <= right.voltage) {
            const int width = right.voltage - left.voltage;
            const int tenths = 10 * left.percent +
                (mv - left.voltage) * 10 * (right.percent - left.percent) / width;
            // Keep a small dead band around each step to avoid e-paper churn.
            if (previous >= 0 && previous <= 100 &&
                tenths > previous * 10 - 40 && tenths < previous * 10 + 40)
                return previous;
            return 5 * ((tenths + 25) / 50);
        }
        left = right;
    }
    return 100;
}

using Samples = std::array<uint16_t, 15>;

inline Reading evaluate(Samples samples, uint32_t now, const Reading& previous) {
    // ADC measures half the cell voltage. Ignore isolated spikes but reject
    // noisy bursts, disconnected/implausible values and partial acquisitions.
    std::sort(samples.begin(), samples.end());
    if (samples[12] - samples[2] > 60) return {};
    const int mv = 2 * samples[7];
    const int level = estimatedPercent(mv, previous.current(now).percent);
    if (level == UNKNOWN) return {};
    return {now, uint16_t(mv), int16_t(level)};
}

// Driven exclusively by loop(). Never block for settling or acquire a whole
// burst in one turn. The measurement divider is off between acquisitions.
class Monitor {
public:
    template<class Pins>
    void cancel(Pins& pins) {
        if (active_) pins.enable(false);
        active_ = false;
    }

    template<class Pins>
    bool tick(Pins& pins, uint32_t now) {
        if (!active_) {
            if (completed_ && now - finished_ < PERIOD_MS) return false;
            pins.enable(true);
            started_ = now;
            active_ = true;
            primed_ = false;
            count_ = 0;
            return false;
        }
        if (now - started_ >= 2000) {
            cancel(pins);
            return finish({}, now);
        }
        if (now - started_ < 20) return false;
        if (primed_ && now - sampled_ < 1) return false;
        sampled_ = now;
        const uint32_t adc = pins.adcMillivolts();
        if (!primed_) {
            primed_ = true;  // discard first conversion after switching on
            return false;
        }
        samples_[count_++] = adc <= 3300 ? uint16_t(adc) : 0;
        if (count_ < samples_.size()) return false;
        cancel(pins);
        return finish(evaluate(samples_, now, last_), now);
    }

    Reading current(uint32_t now) const { return last_.current(now); }

private:
    bool finish(Reading result, uint32_t now) {
        completed_ = true;
        finished_ = now;
        last_ = result;
        return true;
    }

    Samples samples_{};
    Reading last_{};
    uint32_t started_ = 0, sampled_ = 0, finished_ = 0;
    unsigned count_ = 0;
    bool active_ = false, completed_ = false, primed_ = false;
};

} // namespace panel_battery
