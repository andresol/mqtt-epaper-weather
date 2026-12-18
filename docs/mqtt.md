# MQTT message format — v1

Publish one retained UTF-8 JSON object (maximum 8192 bytes) on an exact topic.
The display subscribes when it wakes. It cannot receive anything while sleeping.
An example with the current Unix time in seconds, using a local test broker:

```sh
mosquitto_pub -h localhost -t weather/demo -q 1 -r \
  -m "{\"v\":1,\"ts\":$(date +%s),\"temperature_c\":6.4}"
```

Use `v: 1`, a fresh `ts` and either a temperature or a usable hourly forecast.
With a valid clock the receiver rejects messages older than 90 minutes or more
than 30 seconds in the future. All timestamps are Unix seconds, not milliseconds.
Use JSON numbers, not strings. Omit unavailable values or use `null`, not zero.

## Optional fields

- `temperature_c`, `observed_at`: outdoor temperature and observation time
  (defaults to `ts`). Set `estimated: true` for a forecast instead of a reading.
- `indoor_c` and `indoor_at`: indoor temperature and its required timestamp.
  The display hides indoor readings older than one hour.
- `wind_ms`, `wind_at`, `feels_c`: wind in m/s, observation time and perceived
  temperature. A wind chill estimate is used where applicable if omitted.
- `condition`: for example `sunny`, `cloudy`, `partlycloudy`, `rainy` or `snowy`.
- `solar_at` and `setting`: next event within 24 hours; true for sunset,
  false for sunrise.
- `source`: short credit, up to 48 bytes. `forecast_at`: forecast timestamp.
- `hours`: 24 consecutive hourly arrays, each containing
  `[timestamp, temperature_c, precipitation_mm, gust_ms]`. Start on a whole UTC
  hour within one hour of now. Each precipitation value covers the next hour.
  Unknown precipitation must not be presented as dry weather.

Run `python3 station/publish.py --demo` for a complete example. You can also
pass a JSON file with `--file`. Its timestamps are not rewritten.

## Optional MET Norway publisher

Provide a descriptive `MET_USER_AGENT` with your own contact address or URL.
Set `LAT` and `LON` locally. This mode sends rounded coordinates to MET Norway
over HTTPS and caches responses under `~/.cache/epd-weather`. The display itself
does not need to contact MET. Omit `--host` to inspect the JSON before publishing.

```sh
python station/publish.py --met "$LAT" "$LON" --host mqtt.example --topic weather/forecast
```

Review [MET's terms](https://api.met.no/doc/TermsOfService) before using
the service. Retain attribution when redistributing forecast data. The example
converts [MET Norway Locationforecast](https://api.met.no/weatherapi/locationforecast/2.0/documentation)
data ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)) into hourly arrays.

## Optional status

Reporting is off by default. When enabled, allow the display to publish to
`<weather-topic>/status/<device-id>` and the same path with `/version` appended.
The device ID is derived from the board's MAC and shown during setup. Status
includes voltage, estimated charge, version, wake schedule and weather receipt.
Timings describe the previous completed cycle. A retained status does **not**
indicate that the device is currently online. Do not share a live status payload,
setup QR code, diagnostic screen or configuration in a public issue.
