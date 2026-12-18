#pragma once
#include <WebServer.h>
#include <qrcode.h>
#include "settings.h"
#include "policy.h"

namespace station {

// Only on RESET or cold power-on. No setup service on the LAN.
// Ephemeral WPA2 key on local display, one client, POST nonce, no saved
// passwords returned to the browser.
inline const char FORM[] PROGMEM = R"html(<!doctype html><html lang="no">
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Værskjerm</title>
<style>
*{box-sizing:border-box}body{font:16px/1.4 system-ui;max-width:30em;background:#f4f6f3;
color:#192f2b;margin:1.5em auto;padding:0 1em}h1{margin:.2em 0}
small{letter-spacing:.08em}label,button,input,select,details{display:block;width:100%}
label,details{margin:.8em 0}details{background:white;border-radius:12px;padding:.85em}
summary{font-weight:600;cursor:pointer}input,select,button{padding:.75em;font:inherit;
margin-top:.3em;border:1px solid #b3c4be;border-radius:9px;background:white;color:inherit}
input[type=checkbox]{width:auto;display:inline}button{background:#11614f;color:white;
font-weight:600;border:0;cursor:pointer}[hidden]{display:none!important}
p{font-size:14px}
</style>
<small>VÆRSKJERM · @version@</small><h1>@heading@</h1><p>@summary@</p>
<form method="post" action="/save" id="settings">
<input type="hidden" name="token" value="@token@">
<label>Wi-Fi<select name="net" id="net">
@networkOption@
<option value="new">Nytt Wi-Fi</option>
</select></label>
<div id="wireless">
<label>Nettverksnavn<input name="ssid" maxlength="32" autocomplete="off"></label>
<label>Wi-Fi-passord<input name="pass" type="password" minlength="8" maxlength="63" autocomplete="new-password"></label>
</div>
<label>Tilkobling<select name="auth" id="auth">
@authOption@
<option value="login">Logg inn på værserveren</option>
<option value="test">Test kun port (sletter MQTT-innloggingen)</option>
<option value="anon">Uten innlogging (anonym)</option></select></label>
<div id="login">
<label>MQTT-bruker<input name="user" maxlength="64" autocomplete="off"></label>
<label>MQTT-passord<input name="secret" type="password" maxlength="64" autocomplete="new-password"></label>
</div>
<details id="endpoint" @open@><summary>Sted og værserver</summary>
<label>Sted<input name="label" maxlength="48" required value="@label@"></label>
<label>MQTT-server<input name="host" maxlength="64" required value="@host@"></label>
<label>Port<input name="port" type="number" min="1" max="65535" required value="@port@"></label>
<label>Væremne<input name="topic" required value="@topic@" maxlength="128" autocapitalize="off" spellcheck="false"></label>
<label><input type="checkbox" name="report" value="yes" @checked@> Publiser batteri og driftstid via MQTT</label>
<p>Enhet: @id@ · Kun for betrodde nett. MQTT er ikke kryptert.</p></details>
<details><summary>Adresse og klokke</summary>
<label>Fast IPv4 (tom = automatisk)<input name="address" value="@address@"></label>
<label>Gateway / DNS<input name="gateway" value="@gateway@"></label>
<label>Tidssone (POSIX)<input name="zone" required value="@zone@"></label>
<label>Tidsserver<input name="ntp" value="@ntp@"></label></details>
<button>Lagre og vis været</button></form>
<script>
const form=document.querySelector('#settings');
function fields(id,on){
 const box=document.getElementById(id);
 box.hidden=!on;
 for(const input of box.querySelectorAll('input')){
   input.disabled=!on;
   input.required=on;
 }
}
function sync(){
 fields('wireless',form.elements.net.value==='new');
 fields('login',form.elements.auth.value==='login');
}
form.elements.net.onchange=()=>{
 if(form.elements.net.value==='new'){
    form.elements.address.value='';
    form.elements.gateway.value='';
 }else{
    form.elements.address.value=form.elements.address.defaultValue;
    form.elements.gateway.value=form.elements.gateway.defaultValue;
 }
 sync();
};
form.elements.auth.onchange=sync;
form.addEventListener('invalid',e=>{
 const box=e.target.closest('details');
 if(box)box.open=true;
},true);
sync();
</script>
</html>)html";

inline String randomKey() {
    char key[17];
    snprintf(key, sizeof(key), "%08lx%08lx", (unsigned long)esp_random(),
             (unsigned long)esp_random());
    return String(key);
}

inline std::string deviceId() {
    char id[20];
    snprintf(id, sizeof id, "epd-%012llx",
             (unsigned long long)(ESP.getEfuseMac() & 0xffffffffffffULL));
    return id;
}

template<size_t N> bool field(char (&dest)[N], const String& value) {
    if (value.length() >= N || value.length() != strlen(value.c_str())) return false;
    memset(dest, 0, N);
    strlcpy(dest, value.c_str(), N);
    return true;
}

inline bool updateProfile(WebServer& http, Settings& s) {
    const String net = http.arg("net");
    const String auth = http.arg("auth");
    if ((net == "keep" || auth == "keep") && !s.valid()) return false;

    if (net == "new") {
        if (!field(s.ssid, http.arg("ssid")) || !field(s.pass, http.arg("pass"))) return false;
    } else if (net != "keep") return false;

    const String host = http.arg("host");
    const String portText = http.arg("port");
    if (!portText.length() || portText.length() > 5) return false;
    for (size_t i = 0; i < portText.length(); ++i)
        if (portText[i] < '0' || portText[i] > '9') return false;
    const long port = portText.toInt();
    if (port < 1 || port > 65535) return false;
    if (auth == "keep") {
        if (host != s.broker || port != s.port) return false;
        if (http.arg("user").length() || http.arg("secret").length()) return false;
    } else if (auth == "login") {
        s.auth = 2;
        if (!field(s.user, http.arg("user")) || !field(s.secret, http.arg("secret"))) return false;
    } else if (auth == "anon" || auth == "test") {
        s.auth = auth == "anon" ? 1 : 0;
        field(s.user, "");
        field(s.secret, "");
    } else return false;
    if (!field(s.label, http.arg("label")) || !field(s.broker, host) ||
        !field(s.topic, http.arg("topic"))) return false;
    s.port = uint16_t(port);
    s.report = http.arg("report") == "yes";

    IPAddress ip, gw;
    if (!field(s.address, http.arg("address")) || !field(s.gateway, http.arg("gateway")))
        return false;
    if (s.address[0] && (!ip.fromString(s.address) || !gw.fromString(s.gateway) ||
        ip == gw || !ip[3] || ip[3] == 255 || ip[0] != gw[0] || ip[1] != gw[1] ||
        ip[2] != gw[2])) return false;
    return field(s.zone, http.arg("zone")) && field(s.ntp, http.arg("ntp")) && s.valid();
}

inline void showSetup(const std::string& id, const std::string& key) {
    static SetupQR qr;
    qr.side = 0;
    esp_qrcode_config_t config{};
    config.max_qrcode_version = 4;
    config.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
    config.display_func = [](esp_qrcode_handle_t code) {
        const int n = esp_qrcode_get_size(code);
        if (n < 21 || n > SetupQR::limit) return;
        qr.side = n;
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
                qr.ink[y][x] = esp_qrcode_get_module(code, x, y);
    };
    // Generated device IDs and numeric keys contain no Wi-Fi QR delimiters.
    const auto wifi = "WIFI:T:WPA;S:" + id + ";P:" + key + ";;";
    if (esp_qrcode_generate(&config, wifi.c_str()) != ESP_OK) qr.side = 0;
    paint([&](Canvas& c) { setupView(c, id, key, qr); });
    memset(qr.ink, 0, sizeof qr.ink);
}

// A manual exit fetches once and then resumes the daily schedule.
inline void service() {
    WiFi.mode(WIFI_AP);
    const auto key = setupCode([]() { return esp_random(); });
    const String token = randomKey();
    const auto id = deviceId();
    if (!WiFi.softAP(id.c_str(), key.c_str(), 1, false, 1)) {
        WiFi.mode(WIFI_OFF);
        return;
    }
    showSetup(id, key);
    WebServer http(80);
    bool restart = false;
    http.on("/", HTTP_GET, [&]() {
        String page(FORM);
        const Settings cfg = load();
        const auto escaped = [](const char* v) {
            String text(setup_panel::escapeHtml(v).c_str());
            // User labels and topics must not act as template placeholders.
            text.replace("@", "&#64;");
            return text;
        };
        page.replace("@version@", STATION_RELEASE_NUMBER);
        page.replace("@token@", token);
        page.replace("@open@", cfg.valid() ? "" : "open");
        page.replace("@networkOption@", cfg.valid()
            ? "<option value='keep'>Behold nettverket</option>" : "");
        const char* keepAuth = cfg.auth == 2 ? "Behold innloggingen" :
                               cfg.auth == 1 ? "Fortsett uten innlogging" : "Fortsett porttest";
        const String option = String("<option value='keep'>") + keepAuth + "</option>";
        page.replace("@authOption@", cfg.valid() ? option : String(""));
        const char* hint = cfg.valid()
            ? "Velg «Nytt Wi-Fi» for å bytte nettverk. Ved bytte av server eller port "
              "må du velge innlogging på nytt."
            : "Skriv inn Wi-Fi og fyll ut «Sted og værserver». Velg «Uten innlogging» "
              "hvis MQTT-serveren tillater anonyme tilkoblinger.";
        page.replace("@summary@", hint);
        page.replace("@heading@", cfg.valid() ? escaped(cfg.label) : String("Nytt sted"));
        page.replace("@port@", String(cfg.port));
        page.replace("@zone@", escaped(cfg.zone));
        page.replace("@ntp@", escaped(cfg.ntp));
        page.replace("@address@", escaped(cfg.address));
        page.replace("@gateway@", escaped(cfg.gateway));
        page.replace("@checked@", cfg.report ? "checked" : "");
        page.replace("@id@", id.c_str());
        page.replace("@host@", escaped(cfg.broker));
        page.replace("@label@", escaped(cfg.label));
        page.replace("@topic@", escaped(cfg.topic));
        http.sendHeader("Cache-Control", "no-store");
        http.sendHeader("X-Frame-Options", "DENY");
        http.send(200, "text/html; charset=utf-8", page);
    });
    http.on("/save", HTTP_POST, [&]() {
        if (http.arg("token") != token || restart) {
            http.send(403, "text/plain", "Avvist");
            return;
        }
        Settings s = load();
        if (!updateProfile(http, s)) {
            http.send(400, "text/plain; charset=utf-8",
                      "Sjekk nett, tid og felter. Ved serverbytte må du velge innlogging på nytt.");
            return;
        }
        restart = save(s);
        http.send(restart ? 200 : 500, "text/plain", restart ? "Lagret" : "Lagringsfeil");
    });
    http.begin();
    // Require release first. No strap pin is sampled during reset.
    pinMode(USER, INPUT_PULLUP);
    pinMode(BOOT, INPUT_PULLUP);
    bool armed = false;
    const uint32_t start = millis();
    while (!restart && setupOpen(start, millis())) {
        http.handleClient();
        if (!restart) {
            const bool userPressed = !digitalRead(USER);
            const bool bootPressed = !digitalRead(BOOT);
            if (!userPressed && !bootPressed) armed = true;
            if (armed && userPressed != bootPressed) {
                delay(40);
                if (userPressed && !digitalRead(USER) && digitalRead(BOOT)) break;
            }
        }
        delay(2);
    }
    delay(300);
    http.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    if (restart) ESP.restart();
}

} // namespace station
