#include "view.h"
#include "profile.h"
#include "endurance.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <cstdlib>

using namespace station;

struct Frame {
    std::array<gfx_epd::Color, 400*300> pixels;
    void clear(gfx_epd::Color c) { pixels.fill(c); }
    void pixel(int x, int y, gfx_epd::Color c) {
        assert(x >= 0 && y >= 0 && x < 400 && y < 300);
        pixels[y * 400 + x] = c;
    }
    void save(const std::string& path) const {
        std::ofstream out(path, std::ios::binary);
        out << "P6\n400 300\n255\n";
        for (auto color : pixels) {
            const int x = color == gfx_epd::White ? 255 : 0;
            out.put(color == gfx_epd::Red ? 206 : x);
            out.put(x);
            out.put(x);
        }
        assert(out.good());
    }
};

void footerTests(Snapshot s, Plan p) {
    using namespace gfx_epd;
    const std::string release = VERSION_LABEL;
    assert(release.front() == 'v' && release.substr(1) + "-mqtt" == station::VERSION);
    for (const char ch : release)
        assert(glyph(wxTickFont, ch).cp == uint32_t(ch));

    Frame screen, expected;
    for (int mode = 0; mode < 3; ++mode) {
        s.source = mode == 2 ? std::string(48, 'W') : "Weather demo";
        s.clockKnown = mode != 2;
        p.percent = mode == 1 ? 25 : 85;
        renderStation(screen, s, p);
        expected.clear(White);
        const auto source = fit(wxTickFont, s.source, 210);
        weather_panel::txt(expected, 10, 291, wxTickFont, source);
        const int w = textWidth(wxTickFont, release);
        const int start = mode == 2 ? 18 + textWidth(wxTickFont, source) : 200 - w / 2;
        assert(start >= 18 + textWidth(wxTickFont, source));
        assert(start + w + 8 <= 390 - textWidth(wxTickFont, tr("ALDER UKJENT", "AGE UNKNOWN")));
        weather_panel::txt(expected, start, 291, wxTickFont, release);
        if (mode == 0)
            weather_panel::txt(expected, 390, 291, wxTickFont, "RESET: Wi-Fi", Black, 2);
        if (mode == 2)
            weather_panel::txt(expected, 390, 291, wxTickFont, tr("ALDER UKJENT", "AGE UNKNOWN"), Red, 2);
        const int footer = 290 * 400;
        assert(std::equal(screen.pixels.begin() + footer, screen.pixels.end(),
                          expected.pixels.begin() + footer));
    }
    std::cout << "PASS: firmware footer, low power, long attribution and clock warning\n";
}

void portalTests() {
    assert(setupCode([] { return 0U; }) == "00000000");
    assert(setupCode([] { return 42U; }) == "00000042");
    assert(setupCode([] { return 4199999999U; }) == "99999999");
    const uint32_t stream[] = {UINT32_MAX, 4200000000U, 100001234U};
    unsigned index = 0;
    assert(setupCode([&] { return stream[index++]; }) == "00001234");
    assert(index == 3);
    uint32_t sample = 8;
    for (unsigned i = 0; i < 10000; ++i) {
        const auto code = setupCode([&] { return sample = sample * 1664525U + 1013904223U; });
        assert(code.size() == 8 && code.find_first_not_of("0123456789") == std::string::npos);
    }
    for (uint32_t start : {0U, UINT32_MAX - 4U}) {
        assert(setupOpen(start, start + 180000U));
        assert(setupOpen(start, start + 299999U));
        assert(!setupOpen(start, start + 300000U));
    }
    std::cout << "PASS: 10000 numeric codes, leading zeros, rejection, 5 min and rollover\n";
}

void connectionTests() {
    for (int success : {1, 2, 3}) {
        unsigned attempts = 0;
        uint32_t elapsed = 1000;
        bool ok = connectWithRetry([&]() { return elapsed; }, [&](uint32_t timeout) {
            assert(timeout == 3500);
            elapsed += timeout;
            return ++attempts == unsigned(success);
        }, [&](uint32_t ms) { elapsed += ms; });
        assert(ok == (success <= 2));
        assert(attempts == (success == 1 ? 1U : 2U));
        assert(elapsed <= 8350);
    }
    uint32_t used = RADIO_MS - 2000;
    unsigned attempts = 0;
    assert(!connectWithRetry([&]() { return used; }, [&](uint32_t timeout) {
        assert(timeout == 200);
        used += timeout;
        ++attempts;
        return false;
    }, [](uint32_t) { assert(false); }));
    assert(attempts == 1);
    Frame frame;
    NetworkInfo info{"device.example", "router.example", "mqtt.example:1883", 2};
    networkView(frame, info, "Teststed", "Ingen kontakt med MQTT-porten",
                "Trykk RESET for Wi-Fi-oppsett");
    std::cout << "PASS: retry, time budget, diagnostic panel\n";
}

void enduranceTests() {
    History h{};
    const int64_t t = 1800000000;
    Plan p{Action::Weather, 90, 4080, 43200};
    for (int i=0; i<=48; i+=12) {
        p.percent = 90 - 5*(i/24);
        p.mv = 4080-2*i;
        observe(h,p,t+3600*i,true);
        if (i<48) assert(h.daysTenths == -1);
    }
    assert(h.daysTenths == 140 && h.samples == 5);
    p.mv += 63;
    observe(h,p,t+49*3600,true);
    assert(h.samples==1 && h.daysTenths<0);
    observe(h,p,t+74*3600,true);
    assert(h.samples==1 && h.daysTenths<0);
    observe(h,p,t+75*3600,false);
    assert(h.samples==0 && h.daysTenths<0);
    observe(h,p,0,true);
    assert(h.samples==0 && h.daysTenths<0);
    assert(windChill(-100,100)==-203 || windChill(-100,100)==-204);
    assert(windChill(-30,0)==-30);
    assert(windChill(-30,10)<-30);
    assert(windChill(NONE,12)==NONE && windChill(210,20)==NONE);
    std::cout << "PASS: days to 10%, cold feel, setup, recharge and gap guards" << std::endl;
}

void scheduleTests() {
    for (const auto level : {25, 85}) {
        Plan p{Action::Weather,level,3900,level==25 ? 86400U : 43200U};
        struct tm start{};
        start.tm_year=126; start.tm_mon=0; start.tm_mday=1; start.tm_hour=7; start.tm_isdst=-1;
        time_t now=mktime(&start);
        const int count=365*(level==25 ? 1 : 2);
        for (int i=0;i<count;++i) {
            const auto seconds = scheduledSeconds(p,now,25000);
            assert(scheduledSeconds(p,now-60,25000)==seconds+60);
            const auto step = sleepUs(seconds,25000)/1000000;
            assert(step>=p.seconds-HOUR && step<=p.seconds+HOUR);
            now+=step;
            struct tm next{};
            localtime_r(&now,&next);
            assert(next.tm_min==0 && next.tm_sec==0);
            assert(next.tm_hour==(level==25 || i%2 ? 7 : 19));
        }
        struct tm end{};
        localtime_r(&now,&end);
        assert(end.tm_year==127 && end.tm_mon==0 && end.tm_mday==1);
        assert(scheduledSeconds(p,0,0)==p.seconds);
    }
    std::cout << "PASS: 1095 wake intervals over both DST transitions, no early repeats" << std::endl;
}

void powerTests() {
    assert(!redraw(Result::Wifi, Result::Wifi, true, 0));
    assert(redraw(Result::Weather, Result::Wifi, true, 0));
    assert(redraw(Result::Wifi, Result::Weather, true, 0));
    assert(redraw(Result::Wifi, Result::Wifi, false, 0));
    assert(redraw(Result::Wifi, Result::Wifi, true, 2));
    assert(redraw(Result::Wifi, Result::Port, true, 0));
    assert(plan({0, 0, 0}).action == Action::Quiet);
    assert(plan({3400, 3400, 3400}).action == Action::Quiet);
    assert(plan({4100, 4110, 3900}).action == Action::Quiet);
    assert(plan({4400, 4400, 4400}).action == Action::Quiet);
    assert(plan({3600, 3602, 3598}).action == Action::Charge);
    assert(plan({3600, 3600, 3600}).seconds == 0);
    assert(plan({3650, 3650, 3650}, true).action == Action::Charge);
    assert(plan({3700, 3700, 3700}, true).action == Action::Weather);
    assert(plan({3670, 3670, 3670}).seconds == 86400);
    assert(plan({3725, 3725, 3725}).seconds == 86400);
    assert(plan({4030, 4030, 4030}).seconds == 43200);
    assert(sleepUs(0, 10700) == 0);
    assert(sleepUs(3600, 10500) == 3589500000ULL);
    assert(sleepUs(10800, 33000) == 10767000000ULL);
    uint64_t total = 0;
    for (unsigned i = 0; i < 28; ++i) {
        uint32_t active = 8000 + i * 59;
        total += sleepUs(43200, active) + active * 1000;
    }
    assert(total == 14ULL * 86400 * 1000000);
    for (int mv = 3450; mv <= 4300; ++mv) {
        auto p = plan({mv, mv, mv});
        assert((p.percent <= 10) == (p.action == Action::Charge));
        assert((p.percent <= 10) == (p.seconds == 0));
    }
    std::cout << "PASS: 28 cycles / 14 days, 851 mV steps, low, noise, reset and timer\n";
}

void profileTests() {
    Settings config;
    assert(config.language == Language::English);
    assert(!config.valid());
    std::strcpy(config.label, "Demo");
    std::strcpy(config.broker, "mqtt.example");
    std::strcpy(config.topic, "weather/demo");
    assert(!config.valid());  // Wi-Fi still missing.
    std::strcpy(config.ssid, "demo");
    std::memset(config.pass, 'x', 7);
    assert(!config.valid());
    config.pass[7] = 'x';
    assert(config.valid());

    assert(!validTopic("weather/+") && !validTopic("#") && !validTopic(""));
    assert(!validTopic(std::string(129, 'x')));
    assert(!hostName("http://mqtt") && !hostName("mqtt/path"));
    assert(statusTopic("weather/demo", "a") != statusTopic("weather/demo", "b"));

    config.auth = 1;
    assert(config.valid());
    config.auth = 2;
    assert(!config.valid());
    std::strcpy(config.user, "demo");
    assert(!config.valid());
    std::memset(config.secret, 'x', 8);
    assert(config.valid());

    // Model a 0.1.0 profile without a language field, then reload as v2.
    Settings first = config;
    first.version = 1;
    Settings restored;
    std::memcpy(static_cast<void*>(&restored), &first, V1_BYTES);
    assert(restoreProfile(restored, V1_BYTES));
    assert(restored.language == Language::Norwegian && restored.version == 2);
    assert(std::memcmp(&restored, &config, V1_BYTES) == 0);
    restored.language = Language::English;
    assert(restoreProfile(restored, sizeof(Settings)));
    assert(restored.language == Language::English);
    assert(!restoreProfile(restored, V1_BYTES));
    assert(!restoreProfile(first, sizeof(Settings)));
    assert(!restoreProfile(first, V1_BYTES - 1));
    restored.language = static_cast<Language>(42);
    assert(!restoreProfile(restored, sizeof(Settings)));
    std::cout << "PASS: profile upgrade, language, credentials, invalid records\n";

    // Anonymous connections must not retain credentials.
    config.auth = 1;
    assert(!config.valid());
    config.auth = 2;
    config.port = 0;
    assert(!config.valid());
    std::cout << "PASS: Wi-Fi, broker, topics and authentication modes\n";
}

int main(int argc, char** argv) {
    assert(argc == 4);
    activeLanguage = Language::Norwegian;
    profileTests();
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    portalTests();
    powerTests();
    enduranceTests();
    scheduleTests();
    connectionTests();
    std::ifstream input(argv[1]);
    std::string data(std::istreambuf_iterator<char>(input), {});
    JsonDocument doc;
    assert(!deserializeJson(doc, data));
    const int64_t now = doc["ts"];
    Snapshot s;
    auto parse = [&](const JsonDocument& x, int64_t at) {
        std::string wire;
        serializeJson(x, wire);
        return decode(reinterpret_cast<const uint8_t*>(wire.data()), wire.size(), at, s);
    };
    assert(parse(doc, now));
    assert(s.measured != NONE && s.low != NONE && s.high != NONE);
    std::cout << "Temperature, wind, gust, rain in tenths: " << s.measured << " "
              << s.wind << " " << s.gust << " " << s.rainTotal << "\n";
    s.place = argv[3];
    Frame frame;
    auto p = plan({4030, 4030, 4030});
    renderStation(frame, s, p);
    frame.save(std::string(argv[2]) + "/weather.ppm");
    footerTests(s, p);
    activeLanguage = Language::English;
    for (int month = 0; month < 12; ++month) {
        std::tm local{};
        local.tm_year = 125;
        local.tm_mon = month;
        local.tm_mday = 28;
        local.tm_hour = 18;
        local.tm_min = 58;
        assert(gfx_epd::textWidth(gfx_epd::firstFont, messageTime(mktime(&local))) <= 108);
    }
    Frame english;
    renderStation(english, s, p);
    english.save(std::string(argv[2]) + "/weather-en.ppm");
    assert(english.pixels != frame.pixels);
    footerTests(s, p);
    assert(weather_panel::value(-65) == "-6.5");
    assert(weather_panel::condition("snowy") == "Snow");
    assert(weather_panel::condition("unknown").empty());
    assert(rainWindow(s).find("Precip. ") == 0);
    assert(gfx_epd::textWidth(gfx_epd::headingFont, "INSIDE") <= 78);
    assert(gfx_epd::textWidth(gfx_epd::wxRangeFont, "NO CLOCK") < 112);
    for (auto font : {&gfx_epd::digits78, &gfx_epd::digits66,
                      &gfx_epd::digits58, &gfx_epd::digits45}) {
        assert(gfx_epd::glyph(*font, '.').cp == '.');
        assert(gfx_epd::glyph(*font, ',').cp == ',');
    }
    for (auto language : {Language::English, Language::Norwegian}) {
        activeLanguage = language;
        auto suffix = language == Language::English ? "-en.ppm" : "-nb.ppm";
        Frame aux;
        chargeView(aux);
        aux.save(std::string(argv[2]) + "/charge" + suffix);
        setupView(aux, "epd-demo", "00000000", SetupQR{});
        aux.save(std::string(argv[2]) + "/setup" + suffix);
        assert(gfx_epd::textWidth(gfx_epd::wxConditionFont, tr("2. Åpne i nettleser", "2. Open in browser")) < 225);
        assert(gfx_epd::textWidth(gfx_epd::headingFont, tr("Trykk RESET etter lading", "Press RESET after charging")) < 380);
    }
    activeLanguage = Language::Norwegian;
    assert(weather_panel::value(-65) == "-6,5");
    assert(weather_panel::condition("snowy") == "Snø");
    std::cout << "PASS: bilingual rendering, measurements, conditions and instructions\n";
    auto previous = frame.pixels;
    for (int test = 1; test <= 3; ++test) {
        renderStation(frame, s, p, test);
        assert(previous != frame.pixels);
        previous = frame.pixels;
    }

    chargeView(frame);
    frame.save(std::string(argv[2]) + "/lade.ppm");
    const auto split = frame.pixels.begin() + 160 * 400;
    assert(std::count(frame.pixels.begin(), split, gfx_epd::Red) > 0);
    assert(std::count(split, frame.pixels.end(), gfx_epd::Black) > 0);
    assert(gfx_epd::textWidth(gfx_epd::headingFont, "Trykk RESET etter lading") < 370);
    const auto parked = frame.pixels;
    frame.clear(gfx_epd::Red);
    chargeView(frame);
    assert(parked == frame.pixels);
    JsonDocument mixed = doc;
    mixed["indoor_c"] = 20.5;
    mixed["indoor_at"] = now;
    mixed["hours"][0][2] = 0;
    mixed["hours"][1][2] = 0.1;
    assert(parse(mixed,now) && s.inside==205 && rainWindow(s).find("Nedbør ")==0);
    mixed["indoor_at"] = now - 3700;
    mixed["hours"][0][2] = nullptr;
    assert(parse(mixed,now) && s.inside==NONE && rainWindow(s)=="Nedbør ukjent");
    assert(!parse(doc, now + 5401));
    assert(!parse(doc, now - 31));
    JsonDocument other = doc;
    other["v"] = 2;
    assert(!parse(other, now));
    other = doc;
    other["observed_at"] = now - 5401;
    assert(parse(other, now) && s.measured == NONE);
    other["forecast_at"] = now - 7201;
    assert(!parse(other, now));
    other = doc;
    other["hours"][1][2] = nullptr;
    assert(parse(other, now) && s.rainTotal == NONE && s.graph.rain[1] == NONE);
    other["hours"][4][0] = now;
    assert(parse(other, now) && !weather_panel::hasHours(s.graph));
    other = doc;
    other["hours"][2][3] = nullptr;
    assert(parse(other, now) && s.gust == NONE);
    other = doc;
    other["wind_ms"] = 10;
    other["temperature_c"] = -39.9;
    assert(parse(other, now) && s.wind == 100 && s.measured == -399);
    renderStation(frame, s, p);
    JsonDocument minimal;
    minimal["v"] = 1;
    minimal["ts"] = now;
    minimal["temperature_c"] = 0.0;
    assert(parse(minimal, now) && s.clockKnown && s.measured == 0 && s.wind == NONE);
    assert(parse(minimal, 0) && !s.clockKnown && !weather_panel::hasHours(s.graph));
    s.place = "Demo";
    renderStation(frame, s, p);
    minimal["temperature_c"] = "not a number";
    assert(!parse(minimal, now));
    minimal["temperature_c"] = -99;
    assert(!parse(minimal, now));
    assert(!decode(nullptr, 0, now, s));
    assert(!decode(nullptr, 8193, now, s));
    std::cout << "PASS: packet, source ages, site, units, clock, missing hours and rendering\n";
}
