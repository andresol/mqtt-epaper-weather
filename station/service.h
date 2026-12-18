#pragma once
#include <WebServer.h>
#include <qrcode.h>
#include "settings.h"
#include "policy.h"

namespace station {

// Only on RESET or cold power-on. No setup service on the LAN.
// Ephemeral WPA2 key on local display, one client, POST nonce, no saved
// credentials or network endpoints returned to the browser.
inline const char FORM[] PROGMEM = R"html(<!doctype html>
<html lang="@language@">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title data-nb="Værskjerm">Weather display</title>
<style>
*{box-sizing:border-box}
body{font:16px/1.4 system-ui;max-width:30em;background:#f4f6f3;
     color:#192f2b;margin:1.5em auto;padding:0 1em}
h1{margin:.2em 0;overflow-wrap:anywhere}
small{letter-spacing:.08em;text-transform:uppercase}
label,button,input,select,details{display:block;width:100%}
label,details{margin:.8em 0}
details{background:white;border-radius:12px;padding:.85em}
summary{font-weight:600;cursor:pointer}
input,select,button{padding:.75em;font:inherit;margin-top:.3em;
     border:1px solid #b3c4be;border-radius:9px;background:white;color:inherit}
input[type=checkbox]{width:auto;display:inline}
button{background:#11614f;color:white;font-weight:600;border:0;cursor:pointer}
[hidden]{display:none!important}
p{font-size:14px}
.language{display:flex;align-items:center;justify-content:space-between}
.language select{width:auto;margin:0}
</style>
<form method="post" action="/save" id="settings">
<input type="hidden" name="token" value="@token@">
<label class="language"><span data-nb="Språk">Language</span>
  <select name="language" required>
    <option value="en" lang="en">English</option>
    <option value="nb" lang="nb" @nbSelected@>Norsk bokmål</option>
  </select>
</label>
<small><span data-nb="Værskjerm">Weather display</span> · @version@</small>
<h1>@heading@</h1>
<p data-new data-nb="Skriv inn Wi-Fi-opplysningene og fyll ut «Sted og værserver». Velg «Uten innlogging» hvis MQTT-serveren tillater det.">Enter your Wi-Fi details and fill in “Location and weather server”. Choose “Anonymous” if your MQTT broker allows it.</p>
<p data-saved data-nb="Velg «Nytt Wi-Fi» for å bytte nettverk. Hvis du endrer server eller port, må du velge innlogging på nytt.">Choose “New Wi-Fi” to switch networks. If you change the broker or port, select a new login option.</p>

<label>Wi-Fi
  <select name="net">
    <option data-saved value="keep" data-nb="Behold nettverket">Keep current network</option>
    <option value="new" data-nb="Nytt Wi-Fi">New Wi-Fi</option>
  </select>
</label>
<div id="wireless">
  <label><span data-nb="Nettverksnavn">Network name</span>
    <input name="ssid" maxlength="32" autocomplete="off">
  </label>
  <label><span data-nb="Wi-Fi-passord">Wi-Fi password</span>
    <input name="pass" type="password" minlength="8" maxlength="63" autocomplete="new-password">
  </label>
</div>
<label><span data-nb="Tilkobling">Connection</span>
  <select name="auth">
    @authOption@
    <option value="login" data-nb="Logg inn på værserveren">Log in to the weather server</option>
    <option value="test" data-nb="Test kun port (sletter MQTT-innloggingen)">Port test only (clears MQTT login)</option>
    <option value="anon" data-nb="Uten innlogging (anonym)">Anonymous (no login)</option>
  </select>
</label>
<div id="login">
  <label><span data-nb="MQTT-bruker">MQTT username</span>
    <input name="user" maxlength="64" autocomplete="off">
  </label>
  <label><span data-nb="MQTT-passord">MQTT password</span>
    <input name="secret" type="password" maxlength="64" autocomplete="new-password">
  </label>
</div>

<details id="endpoint" @open@>
  <summary data-nb="Sted og værserver">Location and weather server</summary>
  <label><span data-nb="Sted">Location</span>
    <input name="label" maxlength="48" required value="@label@">
  </label>
  <p data-saved data-nb="La server, port eller emne stå tomt for å beholde den lagrede verdien.">Leave the broker, port or topic blank to keep its saved value.</p>
  <label><span data-nb="MQTT-server">MQTT broker</span>
    <input name="host" maxlength="64" @required@ autocomplete="off">
  </label>
  <label>Port
    <input name="port" type="number" min="1" max="65535" @required@ value="@port@">
  </label>
  <label><span data-nb="Væremne">Weather topic</span>
    <input name="topic" @required@ maxlength="128" autocapitalize="off" spellcheck="false">
  </label>
  <label><input type="checkbox" name="report" value="yes" @checked@>
    <span data-nb="Publiser batteri og driftstid via MQTT">Publish battery and uptime via MQTT</span>
  </label>
  <p><span data-nb="Enhet">Device</span>: @id@ ·
    <span data-nb="Kun for betrodde nett. MQTT er ikke kryptert.">Trusted networks only. MQTT is not encrypted.</span>
  </p>
</details>

<details>
  <summary data-nb="Adresse og klokke">Address and time</summary>
  <label data-saved id="ipChoice"><input type="checkbox" name="keepIP" value="yes" checked>
    <span data-nb="Behold adresseinnstillingene">Keep address settings</span>
  </label>
  <div id="ipv4">
    <label><span data-nb="Fast IPv4 (tom = automatisk)">Static IPv4 (blank = automatic)</span>
      <input name="address">
    </label>
    <label><span data-nb="Ruter / DNS">Gateway / DNS</span>
      <input name="gateway">
    </label>
  </div>
  <label><span data-nb="Tidssone (POSIX)">Time zone (POSIX)</span>
    <input name="zone" required value="@zone@">
  </label>
  <label data-saved><input type="checkbox" name="keepNTP" value="yes" checked>
    <span data-nb="Behold tidsserveren">Keep time server</span>
  </label>
  <div id="timeServer">
    <label><span data-nb="Tidsserver (valgfritt)">Time server (optional)</span>
      <input name="ntp" value="@ntp@">
    </label>
  </div>
</details>
<button data-nb="Lagre og vis været">Save and show weather</button>
</form>
<script>
const form = document.getElementById('settings');
const inputs = form.elements;
const saved = inputs.auth.querySelector('[value="keep"]') !== null;
for (const item of document.querySelectorAll(saved ? '[data-new]' : '[data-saved]')) {
  item.remove();
}

// Translate only text nodes, never rebuild controls or change their values.
const labels = document.querySelectorAll('[data-nb]');
for (const item of labels) item.dataset.en = item.textContent;
function translate() {
  const language = inputs.language.value;
  document.documentElement.lang = language;
  for (const item of labels) item.textContent = item.dataset[language];
}
inputs.language.onchange = translate;
translate();

function fields(id, on, required = true) {
  const box = document.getElementById(id);
  box.hidden = !on;
  for (const input of box.querySelectorAll('input')) {
    input.disabled = !on;
    input.required = on && required;
  }
}
function sync() {
  const newNetwork = inputs.net.value === 'new';
  fields('wireless', newNetwork);
  fields('login', inputs.auth.value === 'login');
  if (saved) {
    document.getElementById('ipChoice').hidden = newNetwork;
    inputs.keepIP.disabled = newNetwork;
    fields('ipv4', newNetwork || !inputs.keepIP.checked, false);
    fields('timeServer', !inputs.keepNTP.checked, false);
  }
}
inputs.net.onchange = sync;
inputs.auth.onchange = sync;
if (saved) {
  inputs.keepIP.onchange = sync;
  inputs.keepNTP.onchange = sync;
}
form.addEventListener('invalid', event => {
  const box = event.target.closest('details');
  if (box) box.open = true;
}, true);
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
    const bool saved = s.valid();
    const String language = http.arg("language");
    if (language.length() != 2 || (language != "en" && language != "nb")) return false;
    s.language = language == "nb" ? Language::Norwegian : Language::English;

    const String net = http.arg("net");
    const String auth = http.arg("auth");
    const bool keepIP = http.arg("keepIP") == "yes";
    const bool keepNTP = http.arg("keepNTP") == "yes";
    if (!saved && (net == "keep" || auth == "keep" || keepIP || keepNTP)) return false;
    if (keepIP && net != "keep") return false;

    if (net == "new") {
        if (!field(s.ssid, http.arg("ssid")) || !field(s.pass, http.arg("pass"))) return false;
    } else if (net != "keep") return false;

    // Empty endpoint fields on a configured device mean "leave unchanged".
    // Resolve these before checking whether stored credentials can be reused.
    String host = http.arg("host");
    String portText = http.arg("port");
    String topic = http.arg("topic");
    if (saved) {
        if (!host.length()) host = s.broker;
        if (!portText.length()) portText = String(s.port);
        if (!topic.length()) topic = s.topic;
    }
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
        !field(s.topic, topic)) return false;
    s.port = uint16_t(port);
    s.report = http.arg("report") == "yes";

    IPAddress ip, gw;
    if (!keepIP && (!field(s.address, http.arg("address")) ||
                    !field(s.gateway, http.arg("gateway")))) return false;
    if (s.address[0] && (!ip.fromString(s.address) || !gw.fromString(s.gateway) ||
        ip == gw || !ip[3] || ip[3] == 255 || ip[0] != gw[0] || ip[1] != gw[1] ||
        ip[2] != gw[2])) return false;
    return field(s.zone, http.arg("zone")) &&
           (keepNTP || field(s.ntp, http.arg("ntp"))) && s.valid();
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
            // User labels and time zones must not act as template placeholders.
            text.replace("@", "&#64;");
            return text;
        };
        const bool saved = cfg.valid();
        const bool norwegian = cfg.language == Language::Norwegian;
        page.replace("@language@", norwegian ? "nb" : "en");
        page.replace("@nbSelected@", norwegian ? "selected" : "");
        page.replace("@version@", STATION_RELEASE_NUMBER);
        page.replace("@token@", token);
        page.replace("@open@", saved ? "" : "open");
        page.replace("@required@", saved ? "" : "required");
        const char* keepAuth = cfg.auth == 2
            ? "<option value='keep' data-nb='Behold innloggingen'>Keep current login</option>"
            : cfg.auth == 1
            ? "<option value='keep' data-nb='Fortsett uten innlogging'>Stay anonymous</option>"
            : "<option value='keep' data-nb='Fortsett porttest'>Continue port test</option>";
        page.replace("@authOption@", saved ? keepAuth : "");
        page.replace("@heading@", saved ? escaped(cfg.label)
            : String("<span data-nb='Nytt sted'>New location</span>"));
        page.replace("@label@", escaped(cfg.label));
        page.replace("@zone@", escaped(cfg.zone));
        page.replace("@port@", saved ? String("") : String(cfg.port));
        page.replace("@ntp@", saved ? String("") : escaped(cfg.ntp));
        page.replace("@checked@", cfg.report ? "checked" : "");
        page.replace("@id@", id.c_str());
        http.sendHeader("Cache-Control", "no-store");
        http.sendHeader("X-Frame-Options", "DENY");
        http.send(200, "text/html; charset=utf-8", page);
    });
    http.on("/save", HTTP_POST, [&]() {
        // The display language may still be the old one until restart.
        // Use the submitted language even when another field is invalid.
        const String language = http.arg("language");
        bool norwegian = language == "nb";
        const auto reply = [&](int status, const char* nb, const char* en) {
            http.send(status, "text/plain; charset=utf-8", norwegian ? nb : en);
        };
        if (http.arg("token") != token || restart) {
            reply(403, "Avvist", "Request denied");
            return;
        }
        Settings s = load();
        if (language != "en" && language != "nb") norwegian = s.language == Language::Norwegian;
        if (!updateProfile(http, s)) {
            reply(400, "Sjekk språk, nettverk, tid og øvrige felter. Ved bytte av server eller "
                       "port må du velge innlogging på nytt.",
                       "Check the language, network, time and other fields. If you changed "
                       "the broker or port, select a new login option.");
            return;
        }
        restart = save(s);
        if (restart) reply(200, "Lagret", "Saved");
        else reply(500, "Lagringsfeil", "Could not save settings");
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
