#pragma once

#include <cstdint>

namespace station {

// Persisted values. Keep these stable across firmware upgrades.
enum class Language : uint8_t { Norwegian = 0, English = 1 };

// Set once at boot before showing any screen, including the charge notice.
inline Language activeLanguage = Language::English;

inline const char* tr(const char* nb, const char* en) {
    return activeLanguage == Language::Norwegian ? nb : en;
}

} // namespace station
