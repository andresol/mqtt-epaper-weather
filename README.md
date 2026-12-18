# MQTT e-paper weather

A battery-powered weather display for the **RockBase NM-EPD-420**. It wakes up,
reads a retained MQTT message, draws the forecast and goes back to sleep.
The image stays on the panel while the radio is off.

![Synthetic 400 × 300 display with a red temperature curve and black precipitation bars](docs/display.png)

**English · [Norsk bokmål](docs/norsk.md)** — one firmware, two languages.
Both [the Norwegian preview](docs/display-nb.png) and the English preview
above use the same synthetic data and the firmware's own rendering code.

### Switching languages

Open setup (RESET → join the temporary Wi-Fi → http://192.168.4.1).
Choose **English** or **Norsk bokmål** at the top. The form changes immediately.
Keep the existing network and login, then select **Save and show weather**.
The screen changes language after restarting. No rebuild is needed.

New devices start in English. A valid 0.1.0 profile stays in Norwegian when
upgraded in place without erasing flash. The language setting controls the
setup instructions, weather, decimal separator, errors and charging screen.
It does not change your MQTT data, time zone, units, location label or source credit.

## What you need

- An NM-EPD-420 with an ESP32-S3, 16 MB flash, PSRAM and the **GDEY042Z98**
  400 × 300 black/white/red panel. Other 4.2-inch panels may need a different
  driver. Check your board and panel markings before flashing.
- A compatible protected battery with enough charge for setup. The firmware
  checks the battery even with USB power present. Follow the board and
  cell manufacturers' specifications; this software does not control charging.
- Password-protected 2.4 GHz Wi-Fi and an MQTT 3.1.1 broker on a trusted LAN.
- A publisher. Use your own sensors, Home Assistant, Node-RED or the optional
  [Python example](station/publish.py). No Home Assistant installation is required.

**Network boundary:** MQTT here uses plain TCP, not TLS. Do not expose the
broker to the internet. Give the display a separate account with read access
to one weather topic. Only grant status writes if you enable reporting.
Settings, including credentials, are stored locally in device flash, not in
this repository. Treat physical access to the device as trusted.

## Quick start

### 1. Publish an example

From the project root, run the first command to print synthetic JSON offline.
To send it to a broker, use Python 3.11+ in a virtual environment and replace
`mqtt.example` with the broker's LAN hostname or IP address.

```sh
python3 station/publish.py --demo
python3 -m venv .venv
. .venv/bin/activate
python -m pip install paho-mqtt==2.1.0
python station/publish.py --demo --host mqtt.example --topic weather/demo
```

For login, supply `MQTT_USER` and `MQTT_PASSWORD` through the publisher's
environment. This is a one-shot publisher, not a background service. Send a
fresh message before testing. For normal use, refresh the retained data
regularly, e.g. every 15 minutes. See [message format and MET Norway](docs/mqtt.md).

### 2. Build and flash via USB

Install PlatformIO Core. Use a USB data cable and stable power. Back up any
existing firmware and settings first; uploading can replace the partition table.

```sh
pio run -e mqtt-weather
pio run -e mqtt-weather -t upload
```

Use the included board configuration and partition table together. No Wi-Fi
credentials, location or MQTT credentials are needed to compile. This edition
uses USB for firmware updates and has no remote installation endpoint.

### 3. Configure on the display

1. Press **RESET** with at least 35% estimated charge. Scan the QR code or
   join the temporary `epd-…` Wi-Fi using the eight digits on the display.
2. Stay connected despite the no-internet warning. Open **http://192.168.4.1**
   within five minutes. This is the device's temporary setup address.
3. Choose your language and enter Wi-Fi details. Under **Connection**, choose MQTT login or
   anonymous access. Port test alone does not fetch weather.
4. Under **Location and weather server**, enter a display label, the broker host and
   port (default 1883), and the exact topic, e.g. `weather/demo`. Under
   **Address and time**, set your POSIX timezone and optional NTP server.
   The defaults are Central European time with DST and `pool.ntp.org`.
5. Press **Save and show weather** to save and restart. On a configured device,
   press RESET, wait for the setup screen, then press **USER** to fetch
   immediately without saving changes.

## Refresh schedule

| Estimated battery | Wake schedule |
| --- | --- |
| Above 30% | 07:00 and 19:00 local time |
| 11–30% | 07:00 local time |
| 10% or less | Charge notice if voltage permits, then no scheduled wake |

Without a valid clock the display uses 12/24-hour intervals and marks the
age of the data as unknown. The time shown is the message time, not a live clock.
After charging, press RESET. Voltage estimates are approximate. Low or
unstable voltage can leave the last image visible. Deep sleep is not battery
protection. Actual runtime depends on hardware, battery and network conditions.

## Development

After the PlatformIO build, run the host checks with Bash, Python 3 and a
C++17 compiler. The optional preview script also needs zlib development headers.

```sh
bash tests/run.sh
bash tests/preview.sh
```

The tests simulate wake cycles, bad readings, network failures and messages.
They don't measure battery life or verify the physical panel.

## License

Project code: [GPL-3.0-only](LICENSE). The bitmap fonts in `include/fonts.h`
and `station/digits.h` are derived from DejaVu; see [font notices](LICENSE-DejaVu.txt).
PlatformIO fetches third-party dependencies including [GxEPD2](https://github.com/ZinggJM/GxEPD2)
under their respective licenses. [Board documentation](https://github.com/RockBase-lab/NM-EPD-420).
