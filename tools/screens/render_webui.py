#!/usr/bin/env python3
"""Capture the web UI tabs for the docs, without signing in to the device.

Serves the firmware's own page (INDEX_HTML in include/web_server.h) from 127.0.0.1.
Public endpoints (/api/info, /api/schedule, /api/races, /logo.raw) are copied live
from the device; the browser fetches winners and standings from Jolpica as usual.
Login-protected endpoints (/api/config, /api/status) return placeholder values, so
no Telegram token, MAC address or Wi-Fi name ends up in a published image.
Headless Chrome (throwaway profile) captures each tab at 2x into images/WebUI_*.jpg.

  python3 tools/screens/render_webui.py --device 192.168.1.67
"""

import argparse
import http.server
import json
from pathlib import Path
import subprocess
import tempfile
import threading
import time
import urllib.request

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
SHOTS = {  # output name -> (tab hash, season sub-tab)
    "WebUI_Schedule": ("sch", "cal"),
    "WebUI_Drivers": ("sch", "drv"),
    "WebUI_Constructors": ("sch", "con"),
    "WebUI_Settings": ("cfg", None),
    "WebUI_Diagnostics": ("diag", None),
}
# Selects a season sub-tab from ?season=..., for capture only (not in the firmware)
INJECT = ("<script>{const s=new URLSearchParams(location.search).get('season');"
          "if(s)setTimeout(()=>showSeasonTab(s),0)}</script>")


def index_html():
    src = (ROOT / "include/web_server.h").read_text()
    start = src.index('R"rawliteral(') + len('R"rawliteral(')
    return src[start:src.index(')rawliteral"', start)].replace("</body>", INJECT + "</body>")


def firmware_version():
    for line in (ROOT / "include/config.h").read_text().splitlines():
        if line.startswith("#define FIRMWARE_VERSION "):
            return line.split('"')[1]
    raise ValueError("FIRMWARE_VERSION missing from include/config.h")


def fetch(device, path):
    with urllib.request.urlopen(f"http://{device}{path}", timeout=10) as r:
        return r.read()


def placeholders(info, schedule):
    now = int(time.time())
    status = {
        "heap": "148 KB", "uptime": "2d 4h 17m", "ip": "192.168.1.50", "ldr": 412,
        "fw": info["fw"], "built": "Dec 17 2026 09:30:00", "part": "app0",
        "core": "2.0.17", "sdk": "v4.4.7-dirty", "board": "ESP32-2432S028R (CYD 2.8″)",
        "chip": "ESP32-D0WD-V3", "chipRev": 3, "cores": 2, "cpuMhz": 240,
        "flash": 4194304, "device": "F1-1A2B", "mac": "AA:BB:CC:DD:EE:FF", "sd": True,
        "ssid": "HomeWiFi", "rssi": -58, "ntpSynced": True, "ntpLast": now - 13 * 60,
        "now": now, "ntpServer": "pool.ntp.org", "tz": info["tz"],
        "localTime": info["localTime"], "reset": "Power on", "heapMin": 112640,
        "heapMaxBlock": 65524, "fsUsed": 61440, "fsTotal": 131072,
    }
    # Race fields as the device reports them (from its public schedule)
    status.update(raceRound=schedule.get("round", 0), raceName=schedule.get("name", ""),
                  resultsRound=23, season=2027, offSeason=2026)
    config = {"tz": info["tz"], "ntp": "pool.ntp.org", "bot": "", "chat": "",
              "bright": 128, "auth": False}
    return status, config


def serve(routes):
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            path = self.path.split("?")[0]
            body, kind = routes.get(path, (b"{}", "application/json"))
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def trim(path):
    """Crop the empty page background below the footer, keeping a margin."""
    img = Image.open(path).convert("RGB")
    bg = img.getpixel((img.width - 1, img.height - 1))
    w, h = img.size
    px = img.load()
    bottom = h - 1
    while bottom > 0 and all(px[x, bottom] == bg for x in range(0, w, 4)):
        bottom -= 1
    return img.crop((0, 0, w, min(h, bottom + 80)))


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--device", default="f1.local", help="device host or IP")
    args = parser.parse_args()

    info = json.loads(fetch(args.device, "/api/info"))
    info["fw"] = firmware_version()  # the page documents this source, not what the board runs
    schedule = fetch(args.device, "/api/schedule")
    status, config = placeholders(info, json.loads(schedule))
    js = "application/json"
    routes = {
        "/": (index_html().encode(), "text/html; charset=utf-8"),
        "/api/info": (json.dumps(info).encode(), js),
        "/api/schedule": (schedule, js),
        "/api/races": (fetch(args.device, "/api/races"), js),
        "/logo.raw": (fetch(args.device, "/logo.raw"), "application/octet-stream"),
        "/api/admin": (b'{"ok":true}', js),
        "/api/status": (json.dumps(status).encode(), js),
        "/api/config": (json.dumps(config).encode(), js),
        "/api/debug": (b'{"level":3}', js),
        "/api/telegram/status": (b'{"configured":false,"hasLastMessage":false,'
                                 b'"pending":false,"lastResult":-1}', js),
    }
    server = serve(routes)
    port = server.server_address[1]
    try:
        with tempfile.TemporaryDirectory(prefix="f1-webui-") as temp:
            for name, (tab, season) in SHOTS.items():
                url = f"http://127.0.0.1:{port}/" + (f"?season={season}" if season else "") + f"#{tab}"
                raw = Path(temp) / f"{name}.png"
                subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                                "--no-first-run", f"--user-data-dir={temp}/profile",
                                "--force-device-scale-factor=2", "--window-size=1000,3200",
                                "--virtual-time-budget=15000", f"--screenshot={raw}", url],
                               check=True, capture_output=True)
                out = ROOT / "images" / f"{name}.jpg"
                trim(raw).save(out, quality=88, optimize=True)
                print(f"{out.relative_to(ROOT)}  {Image.open(out).size}")
    finally:
        server.shutdown()


if __name__ == "__main__":
    main()
