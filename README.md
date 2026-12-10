# GaggiMate for Gaggiuino Gen3 hardware

This is an unofficial port of [GaggiMate](https://github.com/jniebuhr/gaggimate) to the hardware of a Gaggiuino Gen3 build:

- **Controller:** Gaggiuino PCB v3.0 with its plug-in STM32U585 (Black Pill) board.
- **Screen:** Sunton ESP32-8048S043C, the 4.3" 800×480 touch screen of the Gaggiuino kit.

If your machine already runs Gaggiuino on this hardware, you can switch to GaggiMate firmware without buying new
electronics or changing the wiring. The controller board, screen and harness all stay as they are; only the firmware on
the two boards changes. Your Gaggiuino firmware can be backed up first and restored later.

This project is not affiliated with GaggiMate or Gaggiuino. Questions about this port belong in this repository's
issues, not with either upstream project.

> [!WARNING]
> **Early, lightly tested software that switches mains voltage.** It has run on one machine (Gaggia Classic Pro,
> 230 V / 50 Hz) since December 2026. A firmware or wiring fault can overheat the boiler or run the pump unattended.
> Keep the machine's thermostat and thermal fuse in place, never leave it on unattended while you commission it, and
> read [what is and isn't verified](docs/gaggiuino-conversion.md#status) before you start. You use it at your own risk.

## What works

Tested on mains with a real espresso shot:

- Boiler temperature control (PID), with the thermocouple fault and over-temperature shutdown.
- Pump phase control synchronised to the mains zero crossing, including pressure and flow profiles from GaggiMate.
- Pressure sensor, brew and steam switches, solenoid valve.
- Screen ↔ controller link on the original harness.
- Wireless maintenance: read the controller's log, and update both the controller and the screen over Wi-Fi through the
  screen, with automatic rollback if a new controller image fails to start.

Not done yet: a screen layout made for the 800×480 panel (the upstream layout is used as is), and several items listed
in the guide's [known issues](docs/gaggiuino-conversion.md#known-issues).

## Getting started

Follow **[docs/gaggiuino-conversion.md](docs/gaggiuino-conversion.md)**: what you need, backing up Gaggiuino, flashing
both boards, commissioning, wireless updates and going back to Gaggiuino.

Prebuilt firmware is attached to the [releases](../../releases). To build it yourself, see [Building](#building).

## Building

```
pip install platformio
pio run -e controller-gaggiuino-dev        # controller, with the diagnostic log (recommended while commissioning)
pio run -e controller-gaggiuino            # controller, service build without logging
pio run -e display-sunton8048-gaggiuino    # screen
```

The screen's web interface is embedded at build time; run `scripts/build_webui.sh` first (needs Node.js), or the build
embeds an empty placeholder.

| Environment | What |
|---|---|
| `controller-gaggiuino` | STM32U585 service build: no USB, logging off |
| `controller-gaggiuino-dev` | STM32U585 with USB-CDC log, zero-cross/gate diagnostics and wireless log forwarding |
| `display-sunton8048-gaggiuino` | Sunton screen with the controller link on its UART1 connector (GPIO17/18) |
| `display-sunton8048` | Sunton screen without the controller link (UI development) |
| `controller`, `display`, … | Upstream GaggiMate targets, unchanged |

## Documentation

- [docs/gaggiuino-conversion.md](docs/gaggiuino-conversion.md): conversion guide.
- [docs/gaggiuino-bring-up.md](docs/gaggiuino-bring-up.md): how the Gaggiuino board support is implemented (safe-off,
  watchdog, zero-cross and pump gate, pressure input, dual-bank updates) and the bench and on-machine results.
- [README.upstream.md](README.upstream.md): the upstream GaggiMate README. User documentation for GaggiMate itself
  (screens, profiles, settings, web interface) is at [gaggimate.eu](https://gaggimate.eu/).

## Credits and license

GaggiMate is by [jniebuhr](https://github.com/jniebuhr) and its contributors. This port keeps the full upstream
history. The Gaggiuino board and Sunton hardware support was written for this port, with hardware facts established by
measuring the boards and from Gaggiuino's published wiring diagram, cross-checked against how the original firmware
sets up the hardware.

Gaggiuino is a separate project. This repository contains none of its firmware or source code.

Like GaggiMate, this work is licensed under [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/):
non-commercial use only, with attribution, and derivatives under the same license.
