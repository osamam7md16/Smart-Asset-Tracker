#!/usr/bin/env python3

import serial
import struct
import csv
import os
import time
import threading
import webbrowser
from datetime import datetime

import folium

# ── Configuration ────────────────────────────────────────────────
SERIAL_PORT  = "COM5"        # Windows: COM3 / Linux: /dev/ttyUSB0
BAUD_RATE    = 9600
MAP_FILE     = "asset_map.html"
LOG_FILE     = "event_log.csv"
EVENT_TAMPER = 1
EVENT_SOS    = 2

# ── Colour coding ────────────────────────────────────────────────
COLOUR = {
    EVENT_TAMPER: "red",
    EVENT_SOS:    "orange",
}
LABEL = {
    EVENT_TAMPER: "TAMPER",
    EVENT_SOS:    "SOS",
}

# ── Event storage ────────────────────────────────────────────────
events = []
map_center = [30.0521, 31.2414]   # default: Cairo


def parse_line(line: str) -> dict | None:
    """Parse a CSV line from the Arduino dongle."""
    try:
        parts = line.strip().split(",")
        if len(parts) < 5:
            return None
        return {
            "event_type": int(parts[0]),
            "timestamp":  int(parts[1]),
            "latitude":   float(parts[2]),
            "longitude":  float(parts[3]),
            "ax":         int(parts[4]) if len(parts) > 4 else 0,
            "ay":         int(parts[5]) if len(parts) > 5 else 0,
            "az":         int(parts[6]) if len(parts) > 6 else 0,
            "time_str":   datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        }
    except Exception:
        return None


def log_event(ev: dict):
    """Append event to CSV log file."""
    write_header = not os.path.exists(LOG_FILE)
    with open(LOG_FILE, "a", newline="") as f:
        writer = csv.writer(f)
        if write_header:
            writer.writerow(["Time", "Type", "Latitude", "Longitude",
                             "Accel X", "Accel Y", "Accel Z", "RTC Seconds"])
        writer.writerow([
            ev["time_str"],
            LABEL.get(ev["event_type"], "UNKNOWN"),
            ev["latitude"],
            ev["longitude"],
            ev["ax"], ev["ay"], ev["az"],
            ev["timestamp"],
        ])
    print(f"[LOG] {ev['time_str']}  {LABEL.get(ev['event_type'])}  "
          f"Lat={ev['latitude']:.4f}  Lon={ev['longitude']:.4f}")


def rebuild_map():
    """Regenerate the Folium HTML map with all events."""
    center = map_center if not events else [
        events[-1]["latitude"], events[-1]["longitude"]
    ]
    m = folium.Map(location=center, zoom_start=15)

    for ev in events:
        colour = COLOUR.get(ev["event_type"], "blue")
        label  = LABEL.get(ev["event_type"], "EVENT")
        popup_text = (
            f"<b>{label}</b><br>"
            f"Time: {ev['time_str']}<br>"
            f"Lat: {ev['latitude']:.5f}<br>"
            f"Lon: {ev['longitude']:.5f}<br>"
            f"Accel: {ev['ax']}, {ev['ay']}, {ev['az']}"
        )
        folium.Marker(
            location=[ev["latitude"], ev["longitude"]],
            popup=folium.Popup(popup_text, max_width=250),
            icon=folium.Icon(color=colour, icon="exclamation-sign"),
        ).add_to(m)

    m.save(MAP_FILE)


def serial_reader():
    """Background thread: read serial port and process packets."""
    global map_center
    try:
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=2)
        print(f"[SERIAL] Listening on {SERIAL_PORT} at {BAUD_RATE} baud...")
    except serial.SerialException as e:
        print(f"[ERROR] Cannot open {SERIAL_PORT}: {e}")
        print("[INFO]  Running in demo mode — simulating events.")
        demo_mode()
        return

    while True:
        try:
            raw = ser.readline().decode("ascii", errors="ignore")
            if not raw.strip():
                continue
            ev = parse_line(raw)
            if ev is None:
                continue

            events.append(ev)
            log_event(ev)
            rebuild_map()

            # Auto-open map on first event
            if len(events) == 1:
                webbrowser.open(MAP_FILE)

        except Exception as e:
            print(f"[WARN] Serial read error: {e}")
            time.sleep(1)


def demo_mode():
    """Simulate events for testing without hardware."""
    import random
    print("[DEMO] Generating simulated tamper events...")
    base_lat, base_lon = 30.0521, 31.2414
    for i in range(5):
        time.sleep(3)
        ev = {
            "event_type": EVENT_TAMPER if i % 3 != 2 else EVENT_SOS,
            "timestamp":  i * 10,
            "latitude":   base_lat + random.uniform(-0.002, 0.002),
            "longitude":  base_lon + random.uniform(-0.002, 0.002),
            "ax": random.randint(-1000, 1000),
            "ay": random.randint(-1000, 1000),
            "az": random.randint(14000, 18000),
            "time_str": datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        }
        events.append(ev)
        log_event(ev)
        rebuild_map()
        if i == 0:
            webbrowser.open(MAP_FILE)
        print(f"[DEMO] Event {i+1}/5 plotted on map.")


# ── Entry point ──────────────────────────────────────────────────
if __name__ == "__main__":
    print("=" * 50)
    print("  Smart Asset Tracker — PC Dashboard")
    print("=" * 50)
    print(f"  Serial port : {SERIAL_PORT}")
    print(f"  Map file    : {MAP_FILE}")
    print(f"  Log file    : {LOG_FILE}")
    print("=" * 50)

    # Build an empty initial map
    rebuild_map()
    print(f"[MAP] Initial map saved to {MAP_FILE}")

    # Start serial reader in background thread
    t = threading.Thread(target=serial_reader, daemon=True)
    t.start()

    # Keep main thread alive
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\n[EXIT] Dashboard stopped.")
