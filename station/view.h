#pragma once

#include "forecast.h"
#include "digits.h"
#include "policy.h"
#include "weather_view.h"

namespace station {

template<class C> void chargeView(C& c) {
    c.clear(gfx_epd::White);
    weather_panel::txt(c, 200, 112, gfx_epd::wxCurrent33Font, tr("Jeg må lades", "Charge me"), gfx_epd::Red, 1);
    weather_panel::txt(c, 200, 171, gfx_epd::headingFont, tr("Trykk RESET etter lading", "Press RESET after charging"), gfx_epd::Black, 1);
}

template<class C> void message(C& c, const std::string& heading,
                               const std::string& detail, const std::string& hint) {
    using namespace gfx_epd;
    using weather_panel::txt;
    c.clear(White);
    txt(c, 200, 73, titleFont, heading, Black, 1);
    txt(c, 200, 138, headingFont, detail, Black, 1);
    txt(c, 200, 193, smallFont, hint, Black, 1);
}

// One temporary WPA network, no station or broker credentials.
struct SetupQR {
    static constexpr int limit = 33;  // QR version 4
    int side = 0;
    bool ink[limit][limit]{};
};

template<class C> void setupView(C& c, const std::string& ssid, const std::string& key,
                                const SetupQR& qr) {
    using namespace gfx_epd;
    using namespace weather_panel;
    c.clear(White);
    txt(c, 15, 11, titleFont, tr("Wi-Fi-oppsett", "Wi-Fi setup"));
    txt(c, 384, 19, metaFont, std::to_string(SETUP_MINUTES) + tr(" minutter", " minutes"), Red, 2);
    line(c, 14, 43, 386, 43);
    if (qr.side > 0 && qr.side <= SetupQR::limit) {
        // At least four white modules on all sides.
        const int left = 87 - 2 * qr.side;
        const int top = 128 - 2 * qr.side;
        for (int y = 0; y < qr.side; ++y)
            for (int x = 0; x < qr.side; ++x)
                if (qr.ink[y][x]) rect(c, left + 4*x, top + 4*y, 4, 4, Black);
        txt(c, 175, 64, wxConditionFont, tr("1. Skann med kamera", "1. Scan QR code"));
        txt(c, 175, 91, metaFont, tr("Velg «Koble til»", "Tap Join on your phone"));
    } else {
        txt(c, 15, 66, wxConditionFont, tr("1. Koble mobilen til Wi-Fi", "1. Join the Wi-Fi network"));
        txt(c, 15, 93, metaFont, tr("Bruk nett og kode nedenfor.", "Use the network and code below."));
    }
    txt(c, 175, 128, wxConditionFont, tr("2. Åpne i nettleser", "2. Open in browser"));
    txt(c, 175, 158, headingFont, "192.168.4.1");
    line(c, 14, 213, 386, 213);
    txt(c, 15, 223, wxLabelFont, tr("NETTVERK", "NETWORK"));
    txt(c, 242, 223, wxLabelFont, tr("KODE", "CODE"));
    txt(c, 15, 240, wxConditionFont, ssid);
    txt(c, 242, 240, wxConditionFont, key);
    txt(c, 200, 278, metaFont, tr("Trykk USER for å vise været nå", "Press USER to show weather now"), Black, 1);
}

struct NetworkInfo {
    std::string ip;
    std::string gateway;
    std::string destination;
    unsigned attempts = 0;
};

template<class C> void networkView(C& c, const NetworkInfo& info, const std::string& title,
                                  const std::string& reason, const std::string& hint) {
    using namespace gfx_epd;
    using namespace weather_panel;
    c.clear(White);
    txt(c, 16, 14, titleFont, fit(titleFont, title, 250));
    txt(c, 383, 22, metaFont, "Wi-Fi OK", Black, 2);
    line(c, 16, 54, 383, 54);
    txt(c, 16, 76, headingFont, fit(headingFont, reason, 367), Red);
    txt(c, 16, 125, wxLabelFont, tr("SKJERM", "DISPLAY"));
    txt(c, 133, 120, metaFont, info.ip);
    txt(c, 16, 158, wxLabelFont, tr("RUTER", "ROUTER"));
    txt(c, 133, 153, metaFont, info.gateway);
    txt(c, 16, 191, wxLabelFont, "SERVER");
    txt(c, 133, 186, metaFont, fit(metaFont, info.destination, 248));
    if (info.attempts > 1)
        txt(c, 16, 217, metaFont, tr("Prøvde to ganger", "Tried twice"));
    line(c, 16, 247, 383, 247);
    txt(c, 200, 266, metaFont, fit(metaFont, hint, 370), Black, 1);
}

inline const gfx_epd::Font& distanceFont(const std::string& v, int width) {
    using namespace gfx_epd;
    for (const auto* f : {&digits78, &digits66, &digits58, &wxCurrent53Font, &digits45,
                          &wxCurrent38Font, &wxCurrent33Font})
        if (textWidth(*f, v) <= width) return *f;
    return titleFont;
}

inline std::string messageTime(time_t epoch) {
    if (activeLanguage == Language::Norwegian) return localStamp(epoch, "%d.%m  %H:%M");
    return localStamp(epoch, "%d %b %H:%M");
}

template<class C> void header(C& c, const Plan& p, const Snapshot& s, int step) {
    using namespace gfx_epd;
    using namespace weather_panel;
    const auto ink = p.percent <= 20 ? Red : Black;
    txt(c, 10, 8, titleFont, fit(titleFont, s.place, 106));
    if (step) txt(c, 130, 11, headingFont, "Test " + std::to_string(step) + "/3");
    else if (!s.clockKnown) txt(c, 120, 12, wxRangeFont, tr("UTEN TID", "NO CLOCK"), Red);
    else txt(c, 122, 11, firstFont, messageTime(s.published));
    rect(c, 232, 5, 56, 24, Black);
    const char* badge = p.seconds>=24*HOUR ? tr("1/dag", "1/day") : tr("2/dag", "2/day");
    txt(c, 260, 11, firstFont, badge, White, 1);
    rect(c, 297, 9, 30, 16, ink);
    rect(c, 299, 11, 26, 12, White);
    rect(c, 327, 13, 3, 8, ink);
    rect(c, 301, 13, p.percent * 22 / 100, 8, ink);
    txt(c, 390, 10, wxConditionFont, std::to_string(p.percent) + "%", ink, 2);
    line(c, 10, 34, 390, 34, Black, 2);
}

// A thicker, high-contrast 24-hour curve. Leave missing hours open.
template<class C> void dayGraph(C& c, const weather_panel::Model& g) {
    using namespace gfx_epd;
    using namespace weather_panel;
    if (!hasHours(g)) {
        txt(c, 200, 211, headingFont, tr("Venter på timevarsel", "Waiting for hourly forecast"), Black, 1);
        return;
    }
    int lo = 601, hi = -801, peak = 10;
    for (int i = 0; i < 24; ++i) {
        if (g.temperatures[i] != NONE) {
            lo = std::min(lo, int(g.temperatures[i]));
            hi = std::max(hi, int(g.temperatures[i]));
        }
        if (g.rain[i] != NONE) peak = std::max(peak, int(g.rain[i]));
    }
    auto x = [](int i) { return 44 + (339*i+12)/24; };
    if (hi >= lo) {
        lo = 10 * int(std::floor(lo / 10.0));
        hi = std::max(lo+20, 10 * int(std::ceil(hi / 10.0)));
        auto y = [&](int t) { return 222 - (t-lo)*37/(hi-lo); };
        for (int v : {lo,hi}) {
            txt(c, 37, y(v)-5, wxRangeFont, std::to_string(v/10)+"°", Black, 2);
            for (int i=44;i<=383;i+=5) c.pixel(i,y(v),Black);
        }
        for (int i=1;i<24;++i) {
            const auto a=g.temperatures[i-1], b=g.temperatures[i];
            if (a!=NONE && b!=NONE) line(c,x(i-1),y(a),x(i),y(b),Red,3);
        }
    } else txt(c, 200, 194, firstFont, tr("Temperatur ukjent", "Temperature unknown"), Black, 1);
    for (int i=0;i<24;++i) {
        if (g.rain[i] == NONE) txt(c,x(i)+5,232,footerFont,"·");
        else if (g.rain[i] > 0) {
            int height=std::max(2,14*g.rain[i]/peak);
            rect(c,x(i)+2,241-height,10,height,Black);
        }
    }
    line(c,44,241,383,241);
    for (int i=0;i<=4;++i) txt(c,x(6*i),246,wxRangeFont,g.labels[i],Black,1);
}

template<class C> void renderStation(C& c, const Snapshot& s, const Plan& p, int step=0) {
    using namespace gfx_epd;
    using namespace weather_panel;
    c.clear(White);
    header(c,p,s,step);
    const auto temp = s.measured == NONE ? "—" : value(s.measured)+"°";
    const auto indoor = s.inside == NONE ? "—" : value(s.inside)+"°";
    const auto& main = distanceFont(temp,225);
    const auto& room = distanceFont(indoor,145);
    const auto& insideFont = room.height > digits45.height ? digits45 : room;
    const auto outside = s.estimated ? tr("VARSEL", "FORECAST") : tr("UTE", "OUTSIDE");
    txt(c, 12, 46, headingFont, outside);
    if (s.measured != NONE) {
        const int afterLabel = 26 + textWidth(headingFont, outside);
        txt(c, afterLabel, 48, wxRangeFont, localStamp(s.observed, "%H:%M"));
    }
    txt(c, 124, 68 + (digits78.height-main.height)/3, main, temp, Black, 1);
    rect(c,240,45,2,89,Black);
    if (s.inside!=NONE) {
        txt(c, 261, 46, headingFont, tr("INNE", "INSIDE"));
        txt(c, 343, 48, wxRangeFont, localStamp(s.indoorAt,"%H:%M"));
    } else txt(c,317,46,headingFont,tr("INNE", "INSIDE"),Black,1);
    txt(c, 317, 71, insideFont, indoor, Black, 1);
    const auto kind = condition(s.condition.c_str());
    if (!kind.empty()) {
        icon(c,254,106,s.condition);
        txt(c,297,116,firstFont,fit(firstFont,kind,96));
    }
    const auto left = s.feels!=NONE ? tr("Føles som ", "Feels like ") + value(s.feels,false) + "°"
                   : s.wind!=NONE ? tr("Vind ", "Wind ") + value(s.wind)+" m/s" : tr("Føles som —", "Feels like —");
    const auto window = rainWindow(s);
    const int available = 389 - 12 - 6 - textWidth(wxConditionFont, window);
    const auto& labelFont = textWidth(childFont, left) <= available ? childFont : firstFont;
    txt(c, 12, 148, labelFont, left);
    txt(c, 389, 148, wxConditionFont, window, Black, 2);
    line(c,10,172,390,172);
    dayGraph(c,s.graph);
    line(c,10,264,390,264);
    const auto wind = s.wind==NONE ? tr("Vind —", "Wind —") : tr("Vind ", "Wind ")+value(s.wind)+" m/s";
    const auto total = s.rainTotal==NONE ? tr("24 t: —", "24 h: —") : tr("24 t: ", "24 h: ")+value(s.rainTotal)+" mm";
    const auto solar = s.sun ? std::string(s.setting ? tr("Sol ned ", "Sunset ") : tr("Sol opp ", "Sunrise "))+localStamp(s.sun,"%H:%M") : tr("Soltid —", "Sun —");
    txt(c,10,274,wxRangeFont,wind);
    txt(c,198,274,wxRangeFont,total,Black,1);
    txt(c,389,274,wxRangeFont,solar,Black,2);

    // Keep the version centered unless a long attribution needs extra space.
    const auto source = fit(wxTickFont, s.source, 210);
    const int sourceEnd = 10 + textWidth(wxTickFont, source);
    const int versionX = std::max(200, sourceEnd + 8 + textWidth(wxTickFont, VERSION_LABEL) / 2);
    txt(c, 10, 291, wxTickFont, source);
    txt(c, versionX, 291, wxTickFont, VERSION_LABEL, Black, 1);
    if (!s.clockKnown) txt(c,390,291,wxTickFont,tr("ALDER UKJENT", "AGE UNKNOWN"),Red,2);
    else if (p.percent>=35) txt(c,390,291,wxTickFont,"RESET: Wi-Fi",Black,2);
}

} // namespace station
