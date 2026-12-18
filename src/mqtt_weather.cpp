#include "../station/hardware.h"
#include "../station/service.h"
#include <PubSubClient.h>
#include "../station/endurance.h"
#include <esp_system.h>

using namespace station;

SET_LOOP_TASK_STACK_SIZE(16384);

namespace {
RTC_DATA_ATTR uint32_t wakeCount = 0;
RTC_DATA_ATTR uint32_t lastActiveMs = 0;
RTC_DATA_ATTR uint32_t lastSleepSeconds = 0;
RTC_DATA_ATTR uint8_t savedChannel = 0;
RTC_DATA_ATTR CycleTimes previousTimes{};
CycleTimes timesNow;

RTC_DATA_ATTR History history{};
Snapshot snapshot;
Settings profile;
NetworkInfo networkInfo;
bool received = false;
RTC_DATA_ATTR Result lastFrame = Result::Unknown;

void packet(char* topic, uint8_t* body, unsigned length) {
    if (!strcmp(topic, profile.topic))
        received = decode(body, length, time(nullptr), snapshot);
}

uint32_t currentInterval(const Plan& p) {
    return scheduledSeconds(p,time(nullptr),millis());
}

Result fetch(const Settings& settings, const Plan& p) {
    if (!settings.valid()) return Result::Setup;
    setenv("TZ",settings.zone,1);
    tzset();
    const uint32_t started = millis();
    auto inTime = [&]() { return millis() - started < RADIO_MS; };
    const uint8_t hint = firstChannel(savedChannel);
    savedChannel = 0; // discard a stale hint if this association fails
    const bool startedJoin = connectStation(settings, hint);
    while (startedJoin && WiFi.status() != WL_CONNECTED && inTime()) delay(25);
    timesNow.wifi = millis() - started;
    if (!startedJoin || WiFi.status() != WL_CONNECTED) return Result::Wifi;
    savedChannel = firstChannel(WiFi.channel());
    const uint32_t brokerStart = millis();

    networkInfo.ip = WiFi.localIP().toString().c_str();
    networkInfo.gateway = WiFi.gatewayIP().toString().c_str();
    networkInfo.destination = std::string(settings.broker) + ":" + std::to_string(settings.port);
    if (settings.ntp[0])
        configTzTime(settings.zone, settings.ntp);
    WiFiClient socket;
    IPAddress server;
    if (!server.fromString(settings.broker) && !WiFi.hostByName(settings.broker, server))
        return Result::Dns;
    networkInfo.destination = std::string(server.toString().c_str()) + ":" +
                              std::to_string(settings.port);
    const bool reached = connectWithRetry(
        [&]() { return millis() - started; },
        [&](uint32_t timeout) {
            ++networkInfo.attempts;
            return socket.connect(server, settings.port, int32_t(timeout)) == 1;
        },
        [](uint32_t ms) { delay(ms); });
    if (!reached) return WiFi.status() == WL_CONNECTED ? Result::Port : Result::Wifi;
    if (settings.auth == 0) {
        socket.stop();
        return Result::NeedsUser;
    }
    PubSubClient mqtt(server, settings.port, socket);
    mqtt.setSocketTimeout(1);
    if (!mqtt.setBufferSize(8448)) return Result::Packet;
    mqtt.setCallback(packet);
    const auto id = deviceId();
    const bool loggedIn = settings.auth == 1 ? mqtt.connect(id.c_str()) :
        mqtt.connect(id.c_str(), settings.user, settings.secret);
    if (!loggedIn)
        return mqtt.state() == MQTT_CONNECT_BAD_CREDENTIALS || mqtt.state() == MQTT_CONNECT_UNAUTHORIZED
            ? Result::Login : Result::Handshake;
    if (mqtt.subscribe(settings.topic, 1)) {
        // Complete the MQTT handshake immediately. If needed, let NTP catch
        // up while the retained packet waits in the socket buffer.
        while (settings.ntp[0] && time(nullptr) < weather_panel::CLOCK_MIN &&
               millis() - started < 8500) delay(25);
        while (!received && mqtt.connected() && inTime()) {
            mqtt.loop();
            delay(10);
        }
    }
    // Include TCP, MQTT, the retained forecast and any concurrent clock
    // wait, but not the diagnostic publication.
    timesNow.mqtt = millis() - brokerStart;
    snapshot.place = settings.label;
    if (settings.report) {
        const auto now = int64_t(time(nullptr));
        const auto interval = currentInterval(p);
        const bool normal = wakeCount > 0 && lastActiveMs < 90000;
        observe(history,p,now,normal);
        JsonDocument status;
        status["version"] = VERSION;
        status["samples"] = history.samples;
        if (history.daysTenths >= 0) status["remaining_days"] = history.daysTenths / 10.0;
        else status["remaining_days"] = nullptr;
        if (time(nullptr) >= weather_panel::CLOCK_MIN) status["ts"] = int64_t(time(nullptr));
        status["mv"] = p.mv;
        status["estimate"] = p.percent;
        status["sleep_cycle_s"] = interval;
        status["updates_per_day"] = p.seconds>=24*HOUR ? 1 : 2;
        if (now>=weather_panel::CLOCK_MIN)
            status["next_at"] = now+interval-millis()/1000;
        status["timer_wakes"] = wakeCount;
        status["previous_active_ms"] = lastActiveMs;
        status["previous_cycle_s"] = lastSleepSeconds;
        status["weather_received"] = received;
        status["id"] = id;
        previousTimes.report(status);
        char body[768];
        const auto n = serializeJson(status, body);
        if (n && n < sizeof body) {
            const auto base = statusTopic(settings.topic,id);
            mqtt.publish(base.c_str(),body,true);
            mqtt.publish((base+"/version").c_str(),VERSION,true);
        }
    }
    mqtt.disconnect();
    socket.stop();
    return received ? Result::Weather : Result::Packet;
}

void showFailure(Result result, int testStep, int percent) {
    const char* reason = tr("Venter på værdata", "Waiting for weather data");
    switch (result) {
        case Result::Setup: reason = tr("Mangler oppsett", "Setup required"); break;
        case Result::Wifi: reason = tr("Finner ikke Wi-Fi", "Wi-Fi not found"); break;
        case Result::Port: reason = tr("Ingen kontakt med MQTT-porten", "Cannot reach MQTT port"); break;
        case Result::Dns: reason = tr("Ukjent servernavn", "Unknown server name"); break;
        case Result::Handshake: reason = tr("Porten svarer, MQTT feilet", "Port open, MQTT failed"); break;
        case Result::NeedsUser: reason = tr("Velg innlogging i oppsettet", "Select login in setup"); break;
        case Result::Clock: reason = tr("Mangler riktig klokke", "Clock not set"); break;
        case Result::Login: reason = tr("Sjekk innlogging på serveren", "Check MQTT login"); break;
        default: break;
    }
    const std::string detail = testStep
        ? "Test " + std::to_string(testStep) + "/3" +
          (testStep < 3 ? "   /   2 min" : tr("   /   ferdig", "   /   done"))
        : (percent >= 35 ? tr("Trykk RESET for Wi-Fi-oppsett", "Press RESET for Wi-Fi setup") : tr("Wi-Fi-oppsett krever minst 35 %", "Wi-Fi setup needs 35% charge"));
    const std::string title = profile.label[0] ? profile.label : tr("MQTT Vær", "MQTT Weather");
    if (!networkInfo.ip.empty() && result != Result::Wifi)
        paint([&](Canvas& c) { networkView(c, networkInfo, title, reason, detail); });
    else
        notice(gfx_epd::fit(gfx_epd::titleFont, title, 360), reason, detail);
}

} // namespace

void setup() {
    prepareBoard();
    timesNow = {};
    const bool timer = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
    if (timer) ++wakeCount;
    else {
        wakeCount = lastActiveMs = lastSleepSeconds = 0;
        savedChannel = 0;
        previousTimes = {};
    }
    if (esp_reset_reason() == ESP_RST_BROWNOUT) rest(0);
    const bool parked = chargeLock();
    Plan p = checkBattery(parked);
    if (p.action == Action::Quiet) rest(0);
    profile = load();
    activeLanguage = profile.language;
    if (p.action == Action::Charge) {
        // Reset is the only exit. If the marker is missing, try again
        // only on a manual reset, never with a periodic wake.
        if (!parked) {
            paint([](Canvas& c) { chargeView(c); });
            if (measure() >= 3500) setChargeLock(true);
        }
        rest(0);
    }
    if (parked && !setChargeLock(false)) rest(0);
    WiFi.persistent(false);
    // RESET pulls EN low (like a cold start). After saving the software
    // restart must go straight to weather, not reopen the portal.
    const auto reset = esp_reset_reason();
    const bool manual = reset == ESP_RST_POWERON || reset == ESP_RST_EXT;
    if (!timer && manual && p.percent >= 35) {
        service();
        p = checkBattery(false);
        if (p.action == Action::Quiet) rest(0);
        if (p.action == Action::Charge) {
            paint([](Canvas& c) { chargeView(c); });
            if (measure() >= 3500) setChargeLock(true);
            rest(0);
        }
    }
    const auto result = fetch(profile, p);
    WiFi.disconnect(true, false);
    const bool radioOff = WiFi.mode(WIFI_OFF) && WiFi.getMode() == WIFI_OFF;
    // Do not force a costly refresh after an unexpected voltage collapse.
    if (measure() < 3450) rest(0);
    if (redraw(lastFrame, result, timer, 0)) {
        const uint32_t drawStart = millis();
        startPanelWait(radioOff);
        if (result == Result::Weather)
            paint([&](Canvas& c) { renderStation(c, snapshot, p, 0); });
        else
            showFailure(result, 0, p.percent);
        timesNow.light = finishPanelWait();
        timesNow.display = millis() - drawStart;
        lastFrame = result;
    }
    previousTimes = timesNow;
    lastActiveMs = millis();
    lastSleepSeconds = currentInterval(p);
    rest(lastSleepSeconds);
}

void loop() { rest(0); }
