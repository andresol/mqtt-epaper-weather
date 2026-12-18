"""Run the NM-EPD-420 sleep path against a deterministic ESP-IDF stub."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = r"""
#include <cstdint>
#include <cassert>
#include <map>
#include <set>
#include <string>
#include <iostream>

using gpio_num_t = int;
constexpr int GPIO_NUM_6 = 6, GPIO_NUM_40 = 40, GPIO_NUM_41 = 41, GPIO_NUM_43 = 43;
constexpr int GPIO_NUM_44 = 44, GPIO_NUM_47 = 47;
constexpr int ESP_OK = 0, OUTPUT = 2, ESP_SLEEP_WAKEUP_ALL = 0, GPIO_INTR_LOW_LEVEL = 4;
std::set<int> held, low, outputs, sleepLow;
bool deepHold = false;
bool pin = false, source = false, clockArmed = false;
int busy = 1, fail = 0, naps = 0, pauses = 0;
int64_t now = 0;

void pinMode(int g, int out) { assert(out == OUTPUT && low.count(g)); outputs.insert(g); }
int gpio_set_level(int g, int v) { assert(!v); low.insert(g); return 0; }
int gpio_hold_en(int g) { assert(low.count(g)); held.insert(g); return 0; }
int gpio_hold_dis(int g) { assert(low.count(g)); held.erase(g); return 0; }
int gpio_sleep_sel_dis(int g) { sleepLow.insert(g); return 0; }
void gpio_deep_sleep_hold_en() { deepHold = true; }
void gpio_deep_sleep_hold_dis() { deepHold = false; }
int digitalRead(int g) { assert(g==6); return busy; }
int gpio_wakeup_enable(int g, int level) {
    assert(g==6 && level==GPIO_INTR_LOW_LEVEL && !pin);
    if (fail==1) return -1;
    pin=true;
    return ESP_OK;
}
int esp_sleep_enable_gpio_wakeup() {
    assert(pin);
    if (fail==2) return -1;
    source=true;
    return ESP_OK;
}
int esp_sleep_enable_timer_wakeup(uint64_t us) {
    assert(source && us>0 && us<=500000);
    if (fail==3) return -1;
    if (fail==7) busy=0;  // ready between arming and sleep
    clockArmed=true;
    return ESP_OK;
}
int gpio_wakeup_disable(int g) { assert(pin && g==6); pin=false; return fail==5 ? -1 : 0; }
int esp_sleep_disable_wakeup_source(int s) {
    assert(s==ESP_SLEEP_WAKEUP_ALL);
    source=clockArmed=false;
    return fail==6 ? -1 : 0;
}
int64_t esp_timer_get_time() { return now; }
int esp_light_sleep_start() {
    assert(clockArmed && source && pin && busy);
    ++naps;
    if (fail==4) return -1;
    now += 400000;
    return ESP_OK;
}
void delay(int ms) { assert(ms==1); ++pauses; }

#include "panel_power.h"
using namespace station;
int main() {
    const std::set<int> expected{40,41,43,44,47};
    for (int i=0;i<28;++i) {
        prepareBoard();
        assert(!deepHold && held.empty() && low==expected && outputs==expected);
        assert(sleepLow==expected);
        parkBoard();
        assert(deepHold && held==expected);
    }
    for (int i=-1; i<=255; ++i)
        assert(firstChannel(i) == (i>=1 && i<=13 ? i : 0));
    std::map<std::string,uint32_t> values;
    CycleTimes timings;
    timings.report(values);
    assert(values.empty());
    timings = {1350,230,15440,14910};
    timings.report(values);
    assert(values.size()==4 && values.at("previous_wifi_ms")==1350);
    assert(values.at("previous_mqtt_ms")==230 && values.at("previous_display_ms")==15440);
    assert(values.at("previous_light_ms")==14910);
    for (fail=1; fail<=7; ++fail) {
        PanelNap trial;
        busy=1;
        naps=pauses=0;
        trial.wait();
        assert(!clockArmed && !source && !pin);
        if (fail==7) {assert(!naps && !trial.fallback); continue;}
        assert(trial.fallback && pauses==1);
        const int count=naps;
        trial.wait();
        assert(count==naps && pauses==2);
    }
    fail=0;
    panelNap={};
    naps=0;
    busy=0;
    waitForPanel(nullptr);
    assert(naps==0);
    busy=1;
    for (unsigned i=0;i<26;++i) waitForPanel(nullptr);
    assert(naps==26 && panelNap.sleptUs==10400000);
    for (unsigned i=0;i<1000;++i) waitForPanel(nullptr);
    assert(naps==60 && !clockArmed && !source && !pin);
    std::cout<<"PASS: 28 park/resume cycles, channel bounds, previous timings, "
             <<"BUSY race, 6 failures, stuck high and timer cleanup\n";
}
"""
with tempfile.TemporaryDirectory() as scratch:
    d = Path(scratch)
    for name in ('Arduino.h','driver/gpio.h','esp_sleep.h','esp_timer.h'):
        f = d / name
        f.parent.mkdir(exist_ok=True)
        f.touch()
    (d/'test.cpp').write_text(source)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',
                    '-fsanitize=address,undefined','-no-pie',
                    '-I',str(d),'-I',str(root/'station'),str(d/'test.cpp'),
                    '-o',str(d/'test')],check=True)
    subprocess.run([str(d/'test')], check=True)
