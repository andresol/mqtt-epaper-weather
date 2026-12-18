"""Run the actual setup() sequence with fake battery, RTC, display and network."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
app = (root / 'src/mqtt_weather.cpp').read_text()
setup = app[app.index('void setup() {'):app.index('void loop() {')]

stubs = r"""
#include "policy.h"
#include "power.h"
#include "profile.h"
#include <cassert>
#include <iostream>
using namespace station;
constexpr int ESP_SLEEP_WAKEUP_TIMER = 4, ESP_RST_BROWNOUT = 9, WIFI_OFF = 0;
constexpr int ESP_RST_POWERON = 1, ESP_RST_EXT = 2, ESP_RST_SW = 3;
int portals = 0, afterPortal = 0;
int mv = 4030, reset = ESP_RST_POWERON, atExit = 4030, connections = 0, paintings = 0;
int prepared = 0;
uint8_t savedChannel = 0;
CycleTimes timesNow, previousTimes;
bool waiting = false, radioStopped = false;
void prepareBoard() { ++prepared; radioStopped = false; }
void startPanelWait(bool radioOff) {
    assert(radioOff && radioStopped && !waiting);
    waiting = true;
}
uint32_t finishPanelWait() {
    assert(waiting);
    waiting = false;
    return 14200;
}
int wakeCount = 0, lastActiveMs = 0, lastSleepSeconds = 0;
bool automatic = false, locked = false;
int step = -1, snapshot = 0;
Settings profile;
Result outcome = Result::Weather, lastFrame = Result::Unknown;
struct Canvas {};
struct {
    void persistent(bool) {}
    void disconnect(bool, bool) {}
    bool mode(int m) { assert(m==WIFI_OFF); radioStopped = true; return true; }
    int getMode() { return WIFI_OFF; }
} WiFi;
bool chargeLock() { return locked; }
bool setChargeLock(bool flag) { locked = flag; return true; }
int esp_reset_reason() { return reset; }
int esp_sleep_get_wakeup_cause() { return automatic ? ESP_SLEEP_WAKEUP_TIMER : 0; }
Plan checkBattery(bool blocked) { return plan({mv,mv,mv},blocked); }
int measure() { return atExit; }
Settings load() { return Settings{}; }
int millis() { return 15480; }
void service() {
    ++portals;
    if (afterPortal) mv = afterPortal;

}
uint32_t currentInterval(const Plan& p) { return p.seconds; }
Result fetch(const Settings&, Plan) {
    ++connections;
    if (!automatic) assert(savedChannel==0 && previousTimes.wifi==CycleTimes::missing);
    if (automatic && wakeCount==1 && lastActiveMs==0) {
        // No completed cycle after a brownout or power loss.
        assert(savedChannel==0 && previousTimes.wifi==CycleTimes::missing);
    }
    if (automatic && wakeCount==1 && lastActiveMs!=0) {
        assert(savedChannel==11 && previousTimes.wifi==750 && previousTimes.light==14200);
    }
    timesNow.wifi=750;
    savedChannel=11;
    return outcome;
}
void chargeView(Canvas&) { step = -2; }
template<class F> void paint(F f) { Canvas c; f(c); ++paintings; }
void renderStation(Canvas&, int, Plan, int s) { step = s; }
void showFailure(Result, int s, int) { step = s; ++paintings; }
[[noreturn]] void rest(uint32_t seconds) { throw seconds; }
"""
cases = r"""
void boot(bool timer, unsigned expected) {
    automatic = timer;
    const int initial = prepared;
    try { setup(); assert(false); }
    catch (uint32_t interval) { assert(interval == expected); }
    assert(!waiting && prepared == initial+1);
}
int main() {
    boot(false,43200); assert(step == 0 && portals == 1);
    assert(lastActiveMs>0 && savedChannel==11 && previousTimes.light==14200);
    for (int i=0; i<3; ++i) boot(true,43200);
    assert(wakeCount == 3 && paintings == 4);
    outcome = Result::Wifi;
    for (int i=0; i<336; ++i) boot(true,43200);
    assert(paintings == 5 && connections == 340);
    outcome = Result::Port;
    boot(true,43200); assert(paintings == 6);
    outcome = Result::Weather;
    mv = 3725; boot(true,86400);
    mv = 3670; boot(true,86400);
    assert(portals == 1);
    const int before = connections;
    mv = 3600; boot(true,0);
    assert(locked && step == -2);
    const int oneNotice = paintings;
    mv = 3650; boot(false,0);
    assert(connections == before && paintings == oneNotice);
    mv = 0; boot(false,0);
    mv = 3400; boot(false,0);
    assert(connections == before && paintings == oneNotice);
    mv = 3860; boot(false,43200);
    assert(!locked && connections == before+1);
    reset = ESP_RST_BROWNOUT;
    boot(false,0); assert(connections == before+1);
    assert(savedChannel==0 && lastActiveMs==0 && previousTimes.wifi==CycleTimes::missing);
    reset = 0; atExit = 3200;
    boot(true,0); assert(paintings == oneNotice+1);
    assert(portals == 2);
    reset = ESP_RST_SW;
    atExit = mv = 4030;
    boot(false, 43200); assert(portals == 2);
    reset = ESP_RST_EXT;
    boot(false, 43200); assert(portals == 3 && step == 0);
    mv = 3725;
    boot(false, 86400); assert(portals == 3);
    const int last = connections;
    mv = 4050;
    afterPortal = 3600;
    boot(false, 0); assert(portals == 4 && locked && last == connections);
    std::cout << "PASS: manual portal, no timer or software portal, battery after setup\n";
    std::cout << "PASS: setup, 12/24 h timers, 336 missed Wi-Fi cycles, recovery, "
                 "low lock, RESET, recharge, invalid ADC, collapse and brownout\n";
}
"""
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / 'sim.cpp'
    executable = Path(directory) / 'sim'
    source.write_text(stubs + setup + cases)
    subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                    '-I', str(root/'station'), '-I', str(root/'include'),
                    str(source), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
