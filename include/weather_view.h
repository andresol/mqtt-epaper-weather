#pragma once
#include "epd_text.h"
#include "language.h"
#include "battery.h"
#include "weather_model.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace weather_panel {
using gfx_epd::Black;
using gfx_epd::Color;
using gfx_epd::Font;
using gfx_epd::Red;
using gfx_epd::White;
inline std::string value(int16_t n, bool decimal = true) {
    if (n == MISSING)
        return "—";
    char s[20];
    if (decimal)
        std::snprintf(s, sizeof s, "%s%d%c%d", n < 0 ? "-" : "", std::abs(n) / 10,
                      station::tr(",", ".")[0], std::abs(n) % 10);
    else
        std::snprintf(s, sizeof s, "%d", int(std::round(n / 10.0)));
    return s;
}
inline int inkTop(const Font &f, const std::string &s) {
    int top = f.height;
    for (size_t p = 0; p < s.size();) {
        const auto &g = gfx_epd::glyph(f, gfx_epd::nextCodepoint(s, p));
        for (int y = 0; y < g.height; ++y)
            for (int x = 0; x < g.width; ++x) {
                int bit = y * g.width + x;
                if (f.bits[g.offset + bit / 8] & (0x80 >> (bit % 8)))
                    top = std::min(top, y);
            }
    }
    return top == f.height ? 0 : top;
}
template <class C>
void txt(C &c, int x, int y, const Font &f, const std::string &s, Color color = Black,
         int align = 0) {
    int w = gfx_epd::textWidth(f, s);
    if (align == 1)
        x -= w / 2;
    if (align == 2)
        x -= w;
    gfx_epd::text(c, x, y - inkTop(f, s), f, s, color, 400 - x);
}
template <class C>
void line(C &c, int x0, int y0, int x1, int y1, Color color = Black, int width = 1) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -std::abs(y1 - y0),
        sy = y0 < y1 ? 1 : -1, e = dx + dy;
    while (true) {
        for (int i = 0; i < width; ++i)
            if (x0 >= 0 && x0 < 400 && y0 + i >= 0 && y0 + i < 300)
                c.pixel(x0, y0 + i, color);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * e;
        if (e2 >= dy) {
            e += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            e += dx;
            y0 += sy;
        }
    }
}
template <class C> void rect(C &c, int x, int y, int w, int h, Color color) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            c.pixel(xx, yy, color);
}
inline std::string condition(const char *s) {
    const std::string v = s;
    if (v == "cloudy")
        return station::tr("Skyet", "Cloudy");
    if (v == "partlycloudy")
        return station::tr("Lettskyet", "Partly cloudy");
    if (v == "sunny")
        return station::tr("Sol", "Sunny");
    if (v == "clear-night")
        return station::tr("Klart", "Clear");
    if (v == "rainy")
        return station::tr("Regn", "Rain");
    if (v == "pouring")
        return station::tr("Kraftig regn", "Heavy rain");
    if (v == "snowy")
        return station::tr("Snø", "Snow");
    if (v == "snowy-rainy")
        return station::tr("Sludd", "Sleet");
    if (v == "fog")
        return station::tr("Tåke", "Fog");
    if (v == "hail")
        return station::tr("Hagl", "Hail");
    if (v.find("lightning") == 0)
        return station::tr("Torden", "Thunder");
    if (v.find("windy") == 0)
        return station::tr("Vind", "Windy");
    return {};
}
// A compact, line-based cloud/sun/moon; always accompanied by a weather label.
template <class C> void icon(C &c, int x, int y, const std::string &kind) {
    auto circle = [&](int cx, int cy, int radius) {
        for (int a = 0; a < 360; ++a) {
            double r = a * 3.141592653589793 / 180;
            int xx = int(std::round(cx + std::cos(r) * radius)),
                yy = int(std::round(cy + std::sin(r) * radius));
            c.pixel(x + xx, y + yy, Black);
        }
    };
    if (kind == "sunny" || kind == "partlycloudy") {
        circle(14, 13, 6);
        for (int a = 0; a < 8; ++a) {
            double r = a * 3.141592653589793 / 4;
            line(c, x + 14 + int(std::round(9 * std::cos(r))),
                 y + 13 + int(std::round(9 * std::sin(r))),
                 x + 14 + int(std::round(12 * std::cos(r))),
                 y + 13 + int(std::round(12 * std::sin(r))));
        }
    }
    if (kind == "clear-night") {
        for (int yy = 2; yy < 25; ++yy)
            for (int xx = 4; xx < 28; ++xx)
                if ((xx - 16) * (xx - 16) + (yy - 13) * (yy - 13) < 100 &&
                    (xx - 21) * (xx - 21) + (yy - 8) * (yy - 8) > 81)
                    c.pixel(x + xx, y + yy, Black);
        return;
    }
    if (kind != "sunny") {
        // Draw cloud outline as upper arcs and a straight base, no intersecting circles.
        constexpr int points[][2] = {{4, 23},  {2, 20},  {2, 16},  {5, 12},  {10, 12},
                                     {12, 8},  {17, 6},  {22, 7},  {26, 11}, {26, 13},
                                     {30, 13}, {34, 16}, {34, 20}, {31, 23}, {4, 23}};
        if (kind == "partlycloudy")
            rect(c, x + 1, y + 7, 35, 18, White);
        for (size_t i = 1; i < sizeof(points) / sizeof(points[0]); ++i)
            line(c, x + points[i - 1][0], y + points[i - 1][1], x + points[i][0], y + points[i][1]);
        if (kind == "rainy" || kind == "pouring" || kind == "snowy-rainy")
            for (int xx : {11, 20, 29})
                line(c, x + xx, y + 26, x + xx - 2, y + 29);
        if (kind == "snowy" || kind == "hail")
            for (int xx : {10, 21, 30})
                c.pixel(x + xx, y + 28, Black);
    }
}
inline int hourX(int i) { return 34 + int(std::round(351.0 * i / 24)); }

template <class C> void temperatureCurve(C &c, const Model &m) {
    using namespace gfx_epd;
    int lo = 10000, hi = -10000, peak = 0;
    for (int i = 0; i < 25; ++i)
        if (m.temperatures[i] != MISSING) {
            lo = std::min(lo, int(m.temperatures[i]));
            if (m.temperatures[i] > hi) {
                hi = m.temperatures[i];
                peak = i;
            }
        }
    bool hasTemp = lo != 10000;
    if (hasTemp) {
        lo = int(std::floor(lo / 20.0)) * 20;
        hi = std::max(lo + 40, int(std::ceil(hi / 20.0)) * 20);
    } else {
        lo = 0;
        hi = 100;
    }
    auto yy = [&](int t) { return 192 - int(std::round((t - lo) * 43.0 / (hi - lo))); };
    for (int v : {lo, hi}) {
        int y = yy(v);
        txt(c, 25, y - 4, wxTickFont, std::to_string(v / 10) + "°", Black, 2);
        for (int x = 34; x < 385; x += 4)
            c.pixel(x, y, Black);
    }
    for (int i = 1; i < 25; ++i)
        if (m.temperatures[i - 1] != MISSING && m.temperatures[i] != MISSING)
            line(c, hourX(i - 1), yy(m.temperatures[i - 1]), hourX(i), yy(m.temperatures[i]), Red,
                 2);
    if (!hasTemp)
        txt(c, 211, 165, metaFont, station::tr("Værdata utilgjengelig", "No weather data"), Black, 1);
    else {
        std::string label = value(m.temperatures[peak]) + "°";
        int y = std::max(139, yy(m.temperatures[peak]) - 14);
        int w = textWidth(wxLabelFont, label);
        int center = std::max(34 + w / 2 + 2, std::min(385 - w / 2 - 2, hourX(peak)));
        rect(c, center - w / 2 - 2, y - 1, w + 4, 12, White);
        txt(c, center, y, wxLabelFont, label, Red, 1);
    }
}

template <class C> void precipitation(C &c, const Model &m) {
    using namespace gfx_epd;
    int rainMax = 0;
    for (auto r : m.rain)
        if (r != MISSING)
            rainMax = std::max(rainMax, int(r));
    int scale = std::max(10, ((rainMax + 9) / 10) * 10);
    txt(c, 25, 203, wxTickFont, std::to_string(scale / 10), Black, 2);
    line(c, 34, 222, 385, 222);
    for (int i = 0; i < 24; ++i) {
        if (m.rain[i] == MISSING)
            txt(c, hourX(i) + 5, 211, footerFont, "·");
        else if (m.rain[i] > 0) {
            int y = std::min(221, 222 - int(std::round(m.rain[i] * 21.0 / scale)));
            rect(c, hourX(i) + 2, y, hourX(i + 1) - hourX(i) - 3, 222 - y, Black);
        }
    }
    for (int i = 0; i < 5; ++i)
        txt(c, hourX(i * 6), 227, footerFont, m.labels[i][0] ? m.labels[i] : "--", Black, 1);
}

} // namespace weather_panel
