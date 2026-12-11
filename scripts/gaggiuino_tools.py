#!/usr/bin/env python3
"""Gaggiuino maintenance over Wi-Fi, through the Sunton display (env:display-sunton8048-gaggiuino).

  gaggiuino_tools.py HOST selftest [--pump]                check the conversion; optionally test the pump
  gaggiuino_tools.py HOST log [--out FILE] [--minutes N]   follow the controller log (development controller build)
  gaggiuino_tools.py HOST ota-controller FIRMWARE.bin      flash the controller over the display link
  gaggiuino_tools.py HOST ota-display FIRMWARE.bin         flash the display itself

Standard library only.
"""
import argparse
import json
import sys
import time
import urllib.error
import urllib.request


def get(url, timeout=10):
    with urllib.request.urlopen(url, timeout=timeout) as r:
        return r.read(), r.headers


def post_file(url, path, timeout=300):
    data = open(path, "rb").read()
    req = urllib.request.Request(url, data=data, method="POST", headers={"Content-Type": "application/octet-stream"})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            return r.status, r.read().decode(errors="replace")
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode(errors="replace")


def follow_log(host, out, minutes):
    pos = None
    end = time.time() + minutes * 60 if minutes else None
    sink = open(out, "a", buffering=1) if out else sys.stdout
    partial = ""
    while end is None or time.time() < end:
        try:
            url = f"http://{host}/api/controller-log" + (f"?from={pos}" if pos is not None else "")
            body, headers = get(url)
            if headers.get("X-Log-Lost") == "1" and pos is not None:
                sink.write(f"{time.strftime('%H:%M:%S')} [log lines lost: poll too slow]\n")
            pos = int(headers.get("X-Log-Next", "0"))
            text = partial + body.decode(errors="replace")
            lines = text.split("\n")
            partial = lines.pop()
            stamp = time.strftime("%H:%M:%S")
            for line in lines:
                sink.write(f"{stamp} {line}\n")
        except (urllib.error.URLError, OSError) as e:
            sink.write(f"{time.strftime('%H:%M:%S')} [display unreachable: {e}]\n")
            time.sleep(2)
        time.sleep(1)


def ota_controller(host, path):
    status, text = post_file(f"http://{host}/api/controller-ota", path)
    print(f"upload: HTTP {status} {text}")
    if status != 202:
        return 1
    last = None
    while True:
        time.sleep(1)
        try:
            state = json.loads(get(f"http://{host}/api/controller-ota")[0])
        except (urllib.error.URLError, OSError, ValueError) as e:
            print(f"status unavailable: {e}")
            continue
        line = f"{state['state']} {state['sent']}/{state['total']} {state['error']}"
        if line != last:
            print(line)
            last = line
        if state["state"] in ("done", "failed", "idle"):
            return 0 if state["state"] == "done" else 1


def ota_display(host, path):
    status, text = post_file(f"http://{host}/api/display-ota", path)
    print(f"upload: HTTP {status} {text}")
    return 0 if status == 200 else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("host")
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("selftest").add_argument("--pump", action="store_true", help="confirm and run a three-second flush")
    lp = sub.add_parser("log")
    lp.add_argument("--out")
    lp.add_argument("--minutes", type=float, default=0)
    sub.add_parser("ota-controller").add_argument("firmware")
    sub.add_parser("ota-display").add_argument("firmware")
    a = p.parse_args()
    if a.cmd == "selftest":
        from gaggiuino_selftest import selftest
        return selftest(a.host, a.pump, get)
    if a.cmd == "log":
        follow_log(a.host, a.out, a.minutes)
        return 0
    if a.cmd == "ota-controller":
        return ota_controller(a.host, a.firmware)
    return ota_display(a.host, a.firmware)


if __name__ == "__main__":
    sys.exit(main())
