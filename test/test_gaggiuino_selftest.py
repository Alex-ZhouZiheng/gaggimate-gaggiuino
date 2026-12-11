import contextlib
import io
import unittest
from unittest.mock import Mock, patch

from scripts import gaggiuino_selftest as st

BENCH = "I (4160806) Bench: up=4160s temp=35.23 C tc-error=0 | pressure=0.00 bar counts=126 (0.378 V) valid=1 | error=0"
ZC = "I (4161232) PSM: ZC edges=99 period=10091..10116 us isr-latency-max=2 us early=0 ringing=0 lost=0 (last none)"
GATE = "I (4161232) PSM: gate qualified=1 cps=99 divider=2 width=6000 us duty=0 authorized=0 fired=0 skipped=0 busy=0"
LIVE = [BENCH, ZC, GATE]
PULSES = GATE.replace("authorized=0 fired=0", "authorized=1 fired=12")
GOOD = [(True, "ok")] * 6


class PassiveTest(unittest.TestCase):
    def test_versions_and_transient_connection(self):
        for controller, expected in [("v1", True), ("v2", False), ("", False)]:
            ws = Mock()
            ws.wait.return_value = {"tp": "res:ota-settings", "displayVersion": "v1", "controllerVersion": controller}
            with patch.object(st.ScreenSocket, "connect", side_effect=[OSError(), contextlib.nullcontext(ws)]):
                self.assertEqual(st.versions("screen")[0], expected)
            ws.send.assert_called_once_with("req:ota-settings")

    def test_examples(self):
        for cps, hz in [(98, 50), (99, 50), (101, 50), (118, 60), (121, 60)]:
            gates = GATE.replace("cps=99", f"cps={cps}")
            rows = st.evaluate([[BENCH, gates, ZC]] * 3, False)
            self.assertTrue(all(ok for ok, _ in rows))
            self.assertEqual(rows[3][1], f"{hz} Hz")

    def test_failures_persist_across_window(self):
        for before, after, row in [("tc-error=0", "tc-error=1", 1), ("35.23", "4.99", 1),
                                   ("35.23", "110.1", 1), ("valid=1", "valid=0", 2),
                                   ("qualified=1", "qualified=0", 3), ("cps=99", "cps=110", 3)]:
            bad = [line.replace(before, after) for line in LIVE]
            self.assertFalse(st.evaluate([bad, LIVE], False)[row][0])
        for fault in [*st.FAULTS, 17]:
            bench = BENCH.replace("| error=0", f"| error={fault}")
            self.assertEqual(st.evaluate([[bench], LIVE], False)[4],
                             (False, st.FAULTS.get(fault, f"Controller reported fault {fault}.")))

    def test_no_diagnostics_or_stalled(self):
        self.assertEqual(st.evaluate([], True)[0], (False, st.DEV_HINT))
        self.assertTrue(all(not ok for ok, _ in st.evaluate([["other"]] * 3, False)))
        self.assertFalse(st.evaluate([LIVE, [], []], False)[0][0])

    def test_backlog_and_split_line(self):
        prefix, rest = BENCH[:40].encode(), BENCH[40:].encode() + b"\n"
        chunks = [b"a" * 16383 + b"\n", b"old\n", prefix, rest]
        offset = 100
        def get(url, timeout):
            nonlocal offset
            if offset > 100:
                self.assertTrue(url.endswith(f"from={offset}"))
            body = chunks.pop(0)
            offset += len(body)
            return body, {"X-Log-Next": str(offset)}
        reader = st.LogReader("screen", get)
        deadline = st.time.monotonic() + 1
        reader.seek_live(deadline)
        self.assertEqual(reader.read(deadline)[1], [])
        self.assertEqual(reader.read(deadline)[1], [BENCH])
        reader.get = lambda *a, **k: (b"", {"X-Log-Next":str(offset), "X-Log-Lost":"1"})
        with self.assertRaises(ValueError):
            reader.read(deadline)

    def test_unreachable_and_pump_gating(self):
        with patch.object(st.ScreenSocket, "connect", side_effect=OSError), patch.object(st, "test_pump") as pump:
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(st.selftest("screen", True, Mock(side_effect=OSError)), 1)
            self.assertIn("screen address and Wi-Fi", out.getvalue())
            self.assertTrue(out.getvalue().endswith("7 checks failed\n"))
            pump.assert_not_called()


class PumpTest(unittest.TestCase):
    def setUp(self):
        self.clock = 0
        self.ws = Mock()
        self.connected = False
        self.active = False
        self.duration = 5
        self.lines = [BENCH, PULSES]
        self.poll_error = None

        def wait(predicate, deadline):
            for message in [{"tp":"res:ota-settings"}, {"tp":"res:flush:start", "success":True},
                            {"tp":"evt:status", "process":{"a":int(self.active)}, "pw":0}]:
                if predicate(message):
                    return message
            raise TimeoutError

        self.ws.wait.side_effect = wait
        self.commands = []
        self.ws.send.side_effect = self.commands.append
        self.patch("builtins.input", return_value="PUMP")
        self.patch("scripts.gaggiuino_selftest.passive", return_value=GOOD)
        self.patch("scripts.gaggiuino_selftest.ScreenSocket.connect",
                   side_effect=lambda host: contextlib.nullcontext(self.ws))
        reader = self.patch("scripts.gaggiuino_selftest.LogReader").return_value

        def read(deadline):
            if "req:flush:start" in self.commands and self.poll_error:
                raise self.poll_error
            return 0, self.lines
        reader.read.side_effect = read
        self.patch("scripts.gaggiuino_selftest.time.sleep", side_effect=self.advance)
        self.patch("scripts.gaggiuino_selftest.time.monotonic", side_effect=lambda: self.clock)

    def patch(self, name, **kwargs):
        p = patch(name, **kwargs)
        self.addCleanup(p.stop)
        return p.start()

    def advance(self, delta):
        self.clock += delta

    def run_pump(self):
        def get(url, timeout):
            data = {"connected":self.connected} if url.endswith("/info") else {"flushDuration":self.duration}
            return st.json.dumps(data).encode(), {}
        return st.test_pump("simulated", get)

    def test_confirmed_run(self):
        self.assertTrue(self.run_pump()[0])
        self.assertEqual(self.clock, 3)
        self.assertEqual(self.commands.count("req:flush:start"), 1)
        self.assertIn("req:process:deactivate", self.commands)

    def test_requires_gate_and_pressure_evidence(self):
        for self.lines in [[BENCH, GATE], [PULSES], [BENCH.replace("valid=1", "valid=0"), PULSES],
                           [BENCH, PULSES.replace("authorized=1", "authorized=0")]]:
            self.commands.clear()
            self.assertFalse(self.run_pump()[0])
            self.assertIn("req:process:deactivate", self.commands)

    def test_interrupt_and_log_failure_stop(self):
        for self.poll_error in [KeyboardInterrupt(), OSError(), TimeoutError()]:
            self.commands.clear()
            with self.assertRaises(type(self.poll_error)):
                self.run_pump()
            self.assertIn("req:process:deactivate", self.commands)

    def test_retry_stop_on_new_connection(self):
        def send(cmd):
            self.commands.append(cmd)
            if cmd == "req:process:deactivate" and self.commands.count(cmd) == 1:
                raise OSError
        self.ws.send.side_effect = send
        self.assertTrue(self.run_pump()[0])
        self.assertEqual(self.commands.count("req:process:deactivate"), 2)

    def test_preflight_refusals(self):
        for self.connected, self.active, self.duration in [(True,False,5), (False,True,5), (False,False,0)]:
            self.assertFalse(self.run_pump()[0])
            self.assertNotIn("req:flush:start", self.commands)
        with patch("builtins.input", return_value="no"):
            self.assertFalse(self.run_pump()[0])
        self.assertNotIn("req:flush:start", self.commands)


if __name__ == "__main__":
    unittest.main()
