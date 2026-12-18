"""Single-shot MQTT weather publisher. No Home Assistant or local HTTP server."""
import argparse
from datetime import datetime
from email.utils import parsedate_to_datetime
import hashlib
import json
import math
import os
from pathlib import Path
import time
from urllib.error import HTTPError
from urllib.request import Request, urlopen


def hour_start(now):
    return int(now) // 3600 * 3600


def example(now):
    """Clearly fictional values for first installation."""
    return {
        "v": 1, "ts": now, "temperature_c": 6.4, "condition": "rainy",
        "wind_ms": 4.8, "source": "DEMO",
        "hours": [[hour_start(now) + i * 3600, round(6 + 3 * math.sin(i / 4), 1),
                   max(0, 5 - i) / 2, 6 + i % 5] for i in range(24)]
    }


def timestamp(iso):
    return int(datetime.fromisoformat(iso.replace("Z", "+00:00")).timestamp())


def condition(symbol):
    code = symbol.split("_")[0]
    if "thunder" in code:
        return "lightning-rainy"
    for word, value in (("snow", "snowy"), ("sleet", "snowy-rainy"),
                        ("heavyrain", "pouring"), ("rain", "rainy")):
        if word in code:
            return value
    if code in ("fair", "partlycloudy"):
        return "partlycloudy"
    if code == "clearsky":
        return "clear-night" if symbol.endswith("_night") else "sunny"
    return code


def met_message(raw, now):
    """Convert MET Locationforecast 2.0 to version 1. Never label forecasts as sensors."""
    series = raw["properties"]["timeseries"]
    units = raw["properties"]["meta"]["units"]
    if (units["air_temperature"], units["wind_speed"], units["precipitation_amount"]) != (
            "celsius", "m/s", "mm"):
        raise ValueError("Unexpected units")
    points = [point for point in series if timestamp(point["time"]) >= hour_start(now)][:24]
    if not points or timestamp(points[0]["time"]) > now + 3600:
        raise ValueError("No recent forecast")
    hours = []
    for point in points:
        at = timestamp(point["time"])
        data = point["data"]
        values = data["instant"]["details"]
        rain = data.get("next_1_hours", {}).get("details", {}).get("precipitation_amount")
        gust = values.get("wind_speed_of_gust") if units.get("wind_speed_of_gust") == "m/s" else None
        hours.append([at, values.get("air_temperature"), rain, gust])
    first = points[0]["data"]
    symbol = first.get("next_1_hours", {}).get("summary", {}).get("symbol_code", "unknown")
    return {
        "v": 1, "ts": now, "temperature_c": hours[0][1], "estimated": True,
        "source": "MET Norway / CC BY 4.0", "condition": condition(symbol),
        "wind_ms": first["instant"]["details"].get("wind_speed"),
        "hours": hours,
    }


def forecast(lat, lon, now):
    """Cache per location; use MET's expiry and conditional HTTP requests."""
    agent = os.environ.get("MET_USER_AGENT", "").strip()
    if not agent or not ("@" in agent or "https://" in agent):
        raise ValueError("Set MET_USER_AGENT with an app name and contact address")
    if not -90 <= lat <= 90 or not -180 <= lon <= 180:
        raise ValueError("Invalid coordinates")
    url = ("https://api.met.no/weatherapi/locationforecast/2.0/complete"
           f"?lat={lat:.4f}&lon={lon:.4f}")
    folder = Path.home() / ".cache" / "epd-weather"
    folder.mkdir(parents=True, exist_ok=True, mode=0o700)
    path = folder / (hashlib.sha256(url.encode()).hexdigest() + ".json")
    cache = json.loads(path.read_text()) if path.exists() else {}
    if cache.get("expires", 0) > now:
        return cache["data"]
    headers = {"User-Agent": agent}
    if cache.get("last_modified"):
        headers["If-Modified-Since"] = cache["last_modified"]
    try:
        with urlopen(Request(url, headers=headers), timeout=15) as reply:
            meta = reply.headers
            cache = {"data": json.load(reply), "last_modified": meta.get("Last-Modified")}
    except HTTPError as error:
        if error.code != 304 or not cache:
            raise
        meta = error.headers
    cache["expires"] = (int(parsedate_to_datetime(meta["Expires"]).timestamp())
                        if meta.get("Expires") else now + 1800)
    tmp = path.with_suffix(f".{os.getpid()}.tmp")
    tmp.write_text(json.dumps(cache))
    tmp.replace(path)
    return cache["data"]


def publish(packet, host, port, topic):
    import paho.mqtt.publish as mqtt

    username = os.environ.get("MQTT_USER")
    auth = {"username": username, "password": os.environ["MQTT_PASSWORD"]} if username else None
    if not topic or any(char in topic for char in "+#") or len(topic.encode()) > 128:
        raise ValueError("Use an exact MQTT topic, up to 128 bytes")
    if len(packet) > 8192:
        raise ValueError("Message is larger than 8192 bytes")
    mqtt.single(topic, payload=packet, hostname=host, port=port,
                qos=1, retain=True, auth=auth)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--demo", action="store_true")
    mode.add_argument("--file", type=Path)
    mode.add_argument("--met", type=float, nargs=2, metavar=("LAT", "LON"))
    cli.add_argument("--host", help="Omit to print JSON without MQTT")
    cli.add_argument("--port", type=int, default=1883)
    cli.add_argument("--topic", default="weather/demo")
    args = cli.parse_args()
    now = int(time.time())
    if args.demo:
        data = example(now)
    elif args.file:
        data = json.loads(args.file.read_text())
    else:
        data = met_message(forecast(*args.met, now), now)
    if data.get("v") != 1 or not isinstance(data.get("ts"), int):
        cli.error("Require v=1 and UTC ts in seconds")
    packet = json.dumps(data, allow_nan=False, separators=(",", ":")).encode()
    if args.host:
        publish(packet, args.host, args.port, args.topic)
    else:
        print(packet.decode())


if __name__ == "__main__":
    main()
