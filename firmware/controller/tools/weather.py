#!/usr/bin/env python3
"""The weather for the clock's WEATHER scene, from Open-Meteo (open-meteo.com: no key, free for private use, CC BY 4.0).
serve.py serves it as /weather; only the place goes out, as coordinates (a name once more, to look those up).

    weather.py [PLACE]      what the clock would get, for PLACE or the one in server/weather.txt

PLACE: a name ("Berlin"), or latitude and longitude ("52.52 13.41") where the name isn't enough.
The text:
    WEATHER1
    now 5 80 0              degrees C, the WMO's weather code, 1: night
    day 6 80 4 1            tomorrow and the two after it: weekday (0: Sunday), code, highest, lowest
"""
import datetime
import json
import math
import os
import re
import sys
import threading
import time
import urllib.parse
import urllib.request

PLACE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "server", "weather.txt")
FORECAST = "https://api.open-meteo.com/v1/forecast"
NAMES = "https://geocoding-api.open-meteo.com/v1/search"
FRESH, OLD, AGAIN = 10 * 60, 2 * 3600, 30     # seconds: kept; served when no newer one comes; until the next try then
DAYS = 3


class Failed(Exception):
    pass


def ask(url, **query):
    try:
        with urllib.request.urlopen(f"{url}?{urllib.parse.urlencode(query, safe=',')}", timeout=4) as r:   # (the clock gives up after 5)
            return json.load(r)
    except (OSError, ValueError) as e:
        raise Failed(f"Open-Meteo: {e}")


def stored(path=PLACE):
    """The place in the file, "" if there is none"""
    try:
        with open(path, encoding="utf-8") as f:
            return next((s for s in (line.split("#")[0].strip() for line in f) if s), "")
    except FileNotFoundError:
        return ""


def find(place):
    """(latitude, longitude, what it is)"""
    m = re.fullmatch(r"(-?\d+(?:\.\d+)?)[\s,]+(-?\d+(?:\.\d+)?)", place)
    if m:
        lat, lon = float(m[1]), float(m[2])
        if abs(lat) > 90 or abs(lon) > 180:
            raise Failed(f"{place}: no such coordinates")
        return lat, lon, place
    hits = ask(NAMES, name=place, count=1).get("results")
    if not hits:
        raise Failed(f"{place}: no such place")
    h = hits[0]
    return h["latitude"], h["longitude"], ", ".join(h[k] for k in ("name", "admin1", "country") if h.get(k))


def text(answer):
    """Open-Meteo's answer as the clock reads it"""
    def whole(x):
        return math.floor(x + 0.5)
    try:
        now, daily = answer["current"], answer["daily"]
        out = f"WEATHER1\nnow {whole(now['temperature_2m'])} {int(now['weather_code'])} {int(not now['is_day'])}\n"
        for i in range(1, DAYS + 1):       # 0 is today
            wday = datetime.date.fromisoformat(daily["time"][i]).isoweekday() % 7
            out += f"day {wday} {int(daily['weather_code'][i])} {whole(daily['temperature_2m_max'][i])} {whole(daily['temperature_2m_min'][i])}\n"
        return out
    except (KeyError, IndexError, TypeError, ValueError) as e:
        raise Failed(f"Open-Meteo: an odd answer ({e!r})")


class Weather:
    """The last answer, kept for a while; get() from any thread"""
    def __init__(self, place):
        self.place, self.at, self.last, self.came, self.tried = place, None, None, 0, -math.inf
        self.lock = threading.Lock()

    def where(self):
        if not self.at:
            self.at = find(self.place)
        return self.at[2]

    def get(self):
        with self.lock:
            now = time.monotonic()
            if (not self.last or now - self.came > FRESH) and now - self.tried > AGAIN:
                self.tried = now
                try:
                    self.where()
                    self.last = text(ask(FORECAST, latitude=self.at[0], longitude=self.at[1], current="temperature_2m,weather_code,is_day",
                                         daily="weather_code,temperature_2m_max,temperature_2m_min", timezone="auto", forecast_days=DAYS + 1))
                    self.came = now
                except Failed as e:
                    print(f"weather: {e}", flush=True)
                    if self.last and now - self.came > OLD:
                        self.last = None
            if not self.last:
                raise Failed("no forecast")
            return self.last


if __name__ == "__main__":
    want = " ".join(sys.argv[1:]) or stored()
    if not want:
        sys.exit("weather: which place? weather.py Berlin, or make serve PLACE=Berlin once")
    w = Weather(want)
    try:
        print(w.where())
        print(w.get(), end="")
    except Failed as e:
        sys.exit(f"weather: {e}")
