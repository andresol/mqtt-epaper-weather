#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace setup_panel {

inline bool hasControl(const std::string& text) {
    for (const unsigned char c : text) {
        if (c < 32 || c == 127) return true;
    }
    return false;
}

inline bool validNetwork(const std::string& ssid, const std::string& password) {
    return !ssid.empty() && ssid.size() <= 32 && !hasControl(ssid) &&
           password.size() >= 8 && password.size() <= 63 && !hasControl(password);
}

inline bool validMqtt(const std::string& host, const std::string& user,
                      const std::string& password, unsigned port) {
    if (host.empty()) return user.empty() && password.empty();
    if (host.size() > 64 || user.empty() || user.size() > 64 || password.empty() ||
        password.size() > 64 || port < 1 || port > 65535 || hasControl(user) ||
        hasControl(password)) return false;
    for (const char c : host) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '.')) return false;
    }
    return true;
}

inline std::string escapeHtml(const std::string& value) {
    std::string output;
    for (const char c : value) {
        switch (c) {
        case '&': output += "&amp;"; break;
        case '<': output += "&lt;"; break;
        case '>': output += "&gt;"; break;
        case '"': output += "&quot;"; break;
        case '\'': output += "&#39;"; break;
        case '{': output += "&#123;"; break;
        case '}': output += "&#125;"; break;
        default: output += c;
        }
    }
    return output;
}

} // namespace setup_panel
