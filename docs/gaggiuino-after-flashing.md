# After flashing

Put the boards back, reconnect everything exactly as it was and switch the machine on. Then run the self-test from a
computer on the same Wi-Fi: download `gaggiuino-tools.zip` from the latest [release](../../../releases), unzip it and
run (Python 3, nothing else to install):

```
python gaggiuino_tools.py <screen-ip> selftest
```

```
PASS  Versions — v1.10.0-gaggiuino.2
PASS  Controller link — Receiving fresh diagnostics.
PASS  Thermocouple — 33.44 °C
PASS  Pressure sensor — Reading valid.
PASS  Mains zero crossing — 50 Hz
PASS  Faults — No controller fault.
All checks passed
```

**All checks passed means the conversion worked.** A FAIL line says what to check. Add `--pump` to also run the pump
for 3 seconds (portafilter out, cup under the group); it asks before it starts.

## Updates

Press **Update** in GaggiMate's web interface (open the screen's IP address in a browser). It checks this repository's
[releases](../../../releases) and updates the screen and the controller over Wi-Fi; the controller stays in the
machine. A failed controller update rolls back to the previous version by itself.

Without the button, the same `gaggiuino_tools.py` does it from a computer, and reads the controller log:

```
python gaggiuino_tools.py <screen-ip> ota-controller gaggimate-gaggiuino-controller-dev.bin
python gaggiuino_tools.py <screen-ip> ota-display    gaggimate-gaggiuino-display-sunton8048-app.bin
python gaggiuino_tools.py <screen-ip> log --minutes 10 --out controller.log
```

On v1.10.0-gaggiuino.1, don't press **Update**: that version still looks at upstream GaggiMate. Update the screen with
`ota-display` first.

## Going back to Gaggiuino

With the machine unplugged, use the backups you saved while flashing.

- **Controller**, in STM32CubeProgrammer as in the
  [flashing guide](gaggiuino-conversion.md#controller-stm32cubeprogrammer): open **Option bytes** → **User
  Configuration**. If **SWAP_BANK** is ticked, untick it, press **Apply**, then enter the bootloader and connect again.
  Write `gaggiuino-controller-flash.bin` at `0x08000000`.
- **Screen**: in the [screen flasher](https://alex-zhouziheng.github.io/gaggiuino-to-gaggimate/), choose your backup
  under **Restore a backup** and press **Restore backup**.

## Good to know

- Pressure can read up to about 11 bar while the machine idles: heated water in the closed line. A short brew vents it.
- Don't press the Black Pill's **KEY** button while the machine is plugged in: it shares the zero-cross input.

## Status

The port has run on one machine: a Gaggia Classic Pro, 230 V / 50 Hz, with the standard Gaggiuino Gen3 harness.

| Area | State |
|---|---|
| Boiler PID, thermocouple, over-temperature and thermocouple-fault shutdown | Tested on mains |
| Pump phase control on the mains zero crossing | Tested on mains, 50 Hz |
| Pressure profiles | Tested with a shot: 8.6 bar target held at 8.2–8.9 bar |
| Steam mode | Tested on mains |
| Brew and steam switches | Tested |
| Wireless log, controller and screen updates, controller rollback | Tested |
