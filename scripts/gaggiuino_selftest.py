"""Commissioning checks for the Gaggiuino port, using the screen's public APIs."""
import base64
import contextlib
import hashlib
import http.client
import json
import os
import re
import socket
import struct
import time
from urllib.parse import urlsplit

ERRORS = (OSError, ValueError, http.client.HTTPException)
DEV_HINT = "Self-test needs the development controller build (-dev); install it with Update"
LOG_CHECKS = ("Controller link", "Thermocouple", "Pressure sensor", "Mains zero crossing", "Faults")
BENCH = re.compile(r"\bBench: up=\d+s temp=(\S+) C tc-error=(\d+) \| pressure=\S+ bar "
                   r"counts=-?\d+ \(\S+ V\) valid=(\d+) \| error=(\d+)\s*$")
GATE = re.compile(r"\bPSM: gate qualified=(\d+) cps=(\d+) divider=\d+ width=\d+ us "
                  r"duty=\d+ authorized=(\d+) fired=(\d+) skipped=\d+ busy=\d+\s*$")
FAULTS = {
    1: "Check the J1 cable for a controller send failure.",
    2: "Check the J1 cable for a controller receive failure.",
    3: "Install matching firmware to resolve the protocol error.",
    4: "Check the probe and heater after the thermal protection trip.",
    5: "Check the J1 cable for a screen heartbeat timeout.",
    6: "Check the heater and temperature reading after the autotune timeout.",
}


def remaining(deadline):
    seconds = deadline - time.monotonic()
    if seconds <= 0:
        raise TimeoutError("screen request timed out")
    return seconds


class ScreenSocket:
    """Small RFC 6455 JSON client for the screen's unencrypted /ws endpoint."""

    def __init__(self, sock, stream):
        self.sock, self.stream = sock, stream

    @classmethod
    @contextlib.contextmanager
    def connect(cls, host):
        address = urlsplit("//" + host)
        key = base64.b64encode(os.urandom(16)).decode()
        with socket.create_connection((address.hostname, address.port or 80), timeout=2) as sock:
            sock.sendall((f"GET /ws HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                          f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n").encode())
            with http.client.HTTPResponse(sock) as response:
                response.begin()
                accept = hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()
                if response.status != 101 or response.getheader("Sec-WebSocket-Accept") != base64.b64encode(accept).decode():
                    raise OSError("screen refused WebSocket connection")
                ws = cls(sock, response.fp)
                try:
                    yield ws
                finally:
                    with contextlib.suppress(OSError):
                        ws.frame(8, b"")

    def frame(self, opcode, data):
        # All outgoing requests and control frames are short enough for a one-byte length.
        if len(data) > 125:
            raise ValueError("outgoing WebSocket frame too large")
        mask = os.urandom(4)
        self.sock.settimeout(1)
        self.sock.sendall(bytes((0x80 | opcode, 0x80 | len(data))) + mask +
                          bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

    def send(self, message):
        self.frame(1, json.dumps({"tp": message}).encode())

    def wait(self, predicate, deadline):
        def read(size):
            self.sock.settimeout(remaining(deadline))
            data = self.stream.read(size)
            if len(data) != size:
                raise OSError("screen disconnected")
            return data

        message = bytearray()
        while True:
            flags, length = read(2)
            opcode = flags & 15
            if length == 126:
                length = struct.unpack("!H", read(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", read(8))[0]
            if length + len(message) > 128 * 1024:
                raise ValueError("oversized screen message")
            data = read(length)
            if opcode == 9:
                self.frame(10, data)
            elif opcode == 8:
                raise OSError("screen closed connection")
            elif opcode in (0, 1):
                message.extend(data)
                if flags & 0x80:
                    obj = json.loads(message)
                    if isinstance(obj, dict) and predicate(obj):
                        return obj
                    message.clear()


class LogReader:
    def __init__(self, host, get):
        self.url = f"http://{host}/api/controller-log"
        self.get = get
        self.cursor = None
        self.partial = b""

    def read(self, deadline):
        url = self.url if self.cursor is None else f"{self.url}?from={self.cursor}"
        body, headers = self.get(url, timeout=min(2, remaining(deadline)))
        next_pos = int(headers.get("X-Log-Next", "-1"))
        if next_pos < len(body) or (self.cursor is not None and
                                    (headers.get("X-Log-Lost") == "1" or next_pos != self.cursor + len(body))):
            raise ValueError("controller log cursor lost")
        self.cursor = next_pos
        lines = (self.partial + body).split(b"\n")
        self.partial = lines.pop()
        return len(body), [line.decode(errors="replace") for line in lines]

    def seek_live(self, deadline):
        # The first response starts at the oldest retained byte and is capped at 16 KiB.
        self.cursor = None
        self.partial = b""
        while self.read(deadline)[0] == 16 * 1024:
            pass


def parse(lines):
    benches, gates = [], []
    for line in lines:
        match = BENCH.search(line)
        if match:
            temp, tc, valid, fault = match.groups()
            benches.append((float(temp), int(tc), int(valid), int(fault)))
        match = GATE.search(line)
        if match:
            gates.append(tuple(map(int, match.groups())))
    return benches, gates


def frequency(cps):
    if 98 <= cps <= 101:
        return 50
    if 118 <= cps <= 121:
        return 60
    return 0


def evaluate(batches, empty):
    bench, gate, fresh = [], [], 0
    for batch in batches:
        readings, pulses = parse(batch)
        bench.extend(readings)
        gate.extend(pulses)
        if readings or pulses or any("PSM: ZC edges=" in line for line in batch):
            fresh += 1
    missing = "Check the J1 controller cable for missing diagnostics."
    link_hint = DEV_HINT if empty else missing
    results = [(fresh >= 2, "Receiving fresh diagnostics." if fresh >= 2 else link_hint)]
    if bench:
        temp = bench[-1][0]
        if any(tc for _, tc, _, _ in bench):
            thermo = False, "Check the thermocouple connection for an invalid or stale reading."
        elif not all(5 <= t <= 110 for t, _, _, _ in bench):
            thermo = False, "The probe reads outside the expected 5–110 °C range."
        else:
            thermo = True, f"{temp:g} °C"
        valid = all(v == 1 for _, _, v, _ in bench)
        fault = next((f for _, _, _, f in bench if f), 0)
        faults = (False, FAULTS.get(fault, f"Controller reported fault {fault}.")) if fault else (True, "No controller fault.")
        results.extend([thermo, (valid, "Reading valid." if valid else "Check the pressure sensor connection for an invalid reading.")])
    else:
        results.extend([(False, missing)] * 2)
        faults = False, missing
    if gate:
        good = all(q == 1 and frequency(cps) for q, cps, _, _ in gate)
        results.append((good, f"{frequency(gate[-1][1])} Hz" if good else "Check the zero-cross signal for irregular or missing mains timing."))
    else:
        results.append((False, missing))
    results.append(faults)
    return results


def versions(host):
    # A busy screen can drop a WebSocket handshake while still serving the log.
    for _ in range(2):
        try:
            with ScreenSocket.connect(host) as ws:
                ws.send("req:ota-settings")
                msg = ws.wait(lambda m: m.get("tp") == "res:ota-settings", time.monotonic() + 3)
        except ERRORS:
            continue
        screen, controller = msg.get("displayVersion"), msg.get("controllerVersion")
        if not screen or not controller:
            return False, "Check the controller connection for a missing firmware version."
        if screen != controller:
            return False, f"Install matching firmware for screen {screen} and controller {controller}."
        return True, screen
    return False, "Check the screen address and Wi-Fi for the failed version request."


def passive(host, reader):
    version = versions(host)
    try:
        deadline = time.monotonic() + 9
        reader.seek_live(deadline)
        batches = []
        for _ in range(3):
            time.sleep(1.1)
            batches.append(reader.read(deadline)[1])
        logs = evaluate(batches, not any(batches))
    except ERRORS:
        logs = [(False, "Check the screen address and Wi-Fi for the unavailable controller log.")] * len(LOG_CHECKS)
    return [version] + logs


def telemetry(msg):
    return msg.get("tp") == "evt:status" and "process" in msg and "pw" in msg


def idle(msg):
    process = msg["process"]
    return (process is None or isinstance(process, dict) and process.get("a") == 0) and msg["pw"] == 0


def stop_flush(host, ws):
    # req:flush:stop only ends a hold-to-flush. Deactivate explicitly stops fixed-time flushes too.
    def stop(connection):
        connection.send("req:process:deactivate")
        # A reply to a later request on this connection proves the stop message was processed.
        connection.send("req:ota-settings")
        deadline = time.monotonic() + 3
        connection.wait(lambda m: m.get("tp") == "res:ota-settings", deadline)
        connection.wait(lambda m: telemetry(m) and idle(m), deadline)

    try:
        stop(ws)
    except ERRORS:
        try:
            with ScreenSocket.connect(host) as retry:
                stop(retry)
        except ERRORS as exc:
            raise OSError("Stop the machine locally now because the screen did not confirm the stop.") from exc


def test_pump(host, get):
    if input("Remove the portafilter, place a cup under the group and disconnect Bluetooth scales. "
             "Type PUMP to flush for 3 seconds: ").strip() != "PUMP":
        return False, "Pump test cancelled."
    # Confirmation can take arbitrarily long. Start again at the live tail.
    reader = LogReader(host, get)
    checks = passive(host, reader)
    if not all(ok for ok, _ in checks):
        return False, next(detail for ok, detail in checks if not ok)
    with ScreenSocket.connect(host) as ws:
        scale = json.loads(get(f"http://{host}/api/scales/info", timeout=2)[0])
        if not isinstance(scale, dict) or scale.get("connected") is not False:
            return False, "Disconnect the Bluetooth scale before running the pump test."
        settings = json.loads(get(f"http://{host}/api/settings", timeout=2)[0])
        # A short fixed-duration flush also stops on the screen if the computer loses Wi-Fi.
        duration = settings.get("flushDuration") if isinstance(settings, dict) else None
        if type(duration) is not int or not 0 < duration <= 5:
            return False, "Set Flush duration to 5 seconds on the screen for a bounded pump test."
        reader.seek_live(time.monotonic() + 2)
        ws.send("req:ota-settings")
        deadline = time.monotonic() + 3
        ws.wait(lambda m: m.get("tp") == "res:ota-settings", deadline)
        if not idle(ws.wait(telemetry, deadline)):
            return False, "Wait for the active machine process to finish."
        # Discard telemetry accumulated during preflight before looking for pump evidence.
        reader.read(deadline)
        pressure_seen = fired = False
        end = time.monotonic() + 3
        try:
            ws.send("req:flush:start")
            started = ws.wait(lambda m: m.get("tp") == "res:flush:start", min(end, time.monotonic() + 1))
            if started.get("success") is not True:
                return False, "The screen declined the flush."
            while remaining(end) > 0.35:
                time.sleep(0.2)
                bench, gate = parse(reader.read(end)[1])
                if any(v != 1 or f or tc or not 5 <= t <= 110 for t, tc, v, f in bench):
                    return False, "Check the passive diagnostics for a fault detected during the run."
                if any(q != 1 or not frequency(cps) for q, cps, _, _ in gate):
                    return False, "Mains qualification was lost during the pump test."
                pressure_seen |= bool(bench)
                # report() clears stats each second: positive fired is an increment in this interval.
                fired |= any(auth == 1 and pulses > 0 for _, _, auth, pulses in gate)
            time.sleep(max(0, end - time.monotonic()))
        finally:
            stop_flush(host, ws)
    if not pressure_seen:
        return False, "No fresh pressure reading arrived during the run."
    return (True, "Authorized gate pulses and valid pressure.") if fired else (
        False, "Check the pump command and interlock for missing authorized gate pulses.")


def selftest(host, pump, get):
    results = passive(host, LogReader(host, get))
    labels = ["Versions", *LOG_CHECKS]

    def report(label, result):
        print(f"{'PASS' if result[0] else 'FAIL'}  {label} — {result[1]}", flush=True)

    for label, result in zip(labels, results):
        report(label, result)
    if pump:
        if all(ok for ok, _ in results):
            try:
                result = test_pump(host, get)
            except (EOFError, KeyboardInterrupt):
                result = False, "Pump test interrupted."
            except ERRORS as exc:
                result = False, str(exc) or "The screen connection failed."
        else:
            result = False, "Resolve the passive checks before running the pump."
        report("Pump", result)
        results.append(result)
    failures = sum(not ok for ok, _ in results)
    print(f"{failures} checks failed" if failures else "All checks passed")
    return int(bool(failures))
