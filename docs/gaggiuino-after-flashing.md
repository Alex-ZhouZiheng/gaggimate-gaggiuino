# After flashing: first run, updates and going back

This follows the [flashing guide](gaggiuino-conversion.md). You work on a machine that switches mains voltage: read
each section before you do it.

## Status

The port has run on one machine: a Gaggia Classic Pro, 230 V / 50 Hz, with the standard Gaggiuino Gen3 harness and
the Gaggiuino board's own pressure transducer and thermocouple.

| Area | State |
|---|---|
| Boiler PID, thermocouple, over-temperature and thermocouple-fault shutdown | Tested on mains |
| Zero-cross detection and pump phase control | Tested on mains: 50 Hz qualified, gate fired every half cycle at 100 % |
| Pressure profiles | Tested with a shot: 8.6 bar target held at 8.2–8.9 bar |
| Steam mode | Tested on mains |
| Brew and steam switches | Tested. The third switch input (hot water) is unused on a Gaggia Classic Pro and stays idle |
| Screen ↔ controller link on the original harness | Tested |
| Wireless log, controller and screen updates, controller rollback | Tested |

## The controller log

The development build (`-dev`) writes a diagnostic log, which you read over USB at first and over Wi-Fi later
(section 3). Use it while you commission the machine; switching to the service build is a wireless update once
everything works.

To see the log over USB, open the Black Pill's serial port with any terminal (PuTTY, `pio device monitor`, …); the
speed setting does not matter. With nothing else connected you should see lines like these once a second:

```
PSM: ZC edges=0 period=0..0 us ... lost=0
PSM: gate qualified=0 cps=0 ... authorized=0 fired=0
Bench: up=12s temp=... tc-error=1 | pressure=... | error=4
```

`edges=0` and `qualified=0` are correct without mains. `tc-error=1` / `error=4` mean no thermocouple is connected.

**Never press the Black Pill's KEY button while the machine is on the mains.** It is wired to the zero-cross input
(PA0) and fakes a zero crossing.

## 1. Check both boards together, still without mains

Reinstall the boards in their original places and connect the harness as it was under Gaggiuino. Nothing changes:

- The screen's link to the controller runs on its 4-pin **"UART1"** connector (IO17/IO18), exactly as in Gaggiuino's
  wiring diagram (controller J1 RX ← screen IO17, J1 TX → screen IO18).
- The screen's 1.25 mm power connector only carries 5 V and GND from J1.

With the machine **unplugged**, power the controller from the computer's USB. The controller feeds the screen through
J1. Do not plug in the screen's own USB at the same time, so two 5 V supplies are never joined.

What to expect:

- The screen leaves "waiting for controller" and shows the boiler temperature.
- The controller log stops reporting a timeout, and `temp=` shows room temperature with `tc-error=0`.
- The log shows `Heater: PID Plot: output=1000 ... setpoint=...` at full demand, because the screen asks for brew
  temperature right away. Without mains nothing heats. **This is why the machine must stay unplugged here.**
- Starting a brew on the screen does not move the pump: without zero crossings the controller refuses pump commands
  (`qualified=0 authorized=0`). This is intended.

If the controller resets with `BOR=1` while the screen is attached, the computer's USB port cannot supply both boards:
use a powered hub.

## 2. First run on the mains

Before you plug in:

1. Check isolation. With the machine unplugged, measure resistance between each pin of the mains plug (L and N) and
   the controller's GND. Both must read open circuit.
2. Make sure the machine's own thermostat or thermal fuse is still in circuit.
3. Fill the water tank. Turn the brew and steam switches off.
4. Unplug the computer's charger and run it on battery if a USB cable is still attached.
5. Keep the plug or the power switch within reach. Do not touch anything inside the machine while it is plugged in.

Then go step by step and stop if anything differs:

| Step | Do | Expect | Unplug at once if |
|---|---|---|---|
| Power | Plug in and switch on | Log: `qualified=1 cps=99`–`100` (50 Hz) or `119`–`120` (60 Hz); the temperature starts to rise | It smells, smokes or makes noise; temperature does not rise while the PID asks for full power |
| Heat | Wait 5–10 minutes | The temperature settles near the target; a few degrees of overshoot on the first heat-up is normal | It passes 105 °C and keeps climbing |
| Pump | Without the portafilter, cup under the group, start a brew from the screen for a few seconds, then stop | The valve clicks, the pump runs, water comes out; log `authorized=1`, `fired` increasing; the pump stops when you stop | The pump keeps running after stop |
| Switches | Flip the brew switch on and off; flip the steam switch on and back off | The screen starts and stops a brew; the screen enters steam mode and returns | — |
| Shot | Portafilter with coffee, run a profile | Pressure follows the profile | Pressure reads clearly wrong, for example above 1 bar while nothing happens and the line has been vented |

To keep a USB cable from getting hot in the machine during these tests, you can create a profile with a low target
temperature (30 °C, for example). Once the screen is on Wi-Fi, read the log wirelessly instead (next section) and
remove the USB cable.

Pressure at idle: when the 3-way valve closes, the line between pump and boiler stays sealed, and the water's thermal
expansion raises its pressure while the boiler heats. Idle readings up to about 11 bar on a Gaggia Classic Pro are
real line pressure, not a sensor fault. A short brew or opening the steam knob vents it back to about 0.

## 3. Wireless maintenance

The screen relays the controller's log and firmware updates over Wi-Fi, so the controller can stay inside the machine.
`scripts/gaggiuino_tools.py` drives it (Python 3, no extra packages). Replace `192.168.1.50` with your screen's
address.

```
python scripts/gaggiuino_tools.py 192.168.1.50 log --minutes 10 --out controller.log   # controller log (dev build only)
python scripts/gaggiuino_tools.py 192.168.1.50 ota-controller gaggimate-gaggiuino-controller-dev.bin
python scripts/gaggiuino_tools.py 192.168.1.50 ota-display    gaggimate-gaggiuino-display-sunton8048-app.bin
```

A controller update cuts all outputs, writes the inactive flash bank, checks it and switches banks. The new image runs
on trial and is kept after 60 s with the screen connected. If it crashes or the watchdog fires before then, the
controller switches back to the previous image by itself. A power cut during the trial keeps the new image.

For the screen, use the `-app.bin` file (not the merged image) with `ota-display`.

The "Update" button in GaggiMate's web interface checks **this repository's** releases from v1.10.0-gaggiuino.2 on,
and updates the controller (with the development build) and the screen. It only sees full releases, not
pre-releases.

**On v1.10.0-gaggiuino.1, do not press "Update".** That version still checks upstream GaggiMate, whose images are for
other screens: the controller rejects an image that is not for the STM32, but the screen would need a USB flash to
recover. Update to a later version with `ota-display` first.

## 4. Going back to Gaggiuino

Unplug the machine from the mains.

Controller, in DFU mode (BOOT0 + NRST) and connected in STM32CubeProgrammer as in the
[flashing guide](gaggiuino-conversion.md#controller-stm32cubeprogrammer):

1. Check the bank setting. GaggiMate's wireless updates toggle the option `SWAP_BANK`. Open **Option bytes**,
   **User Configuration**. If **SWAP_BANK** is ticked, untick it and press **Apply**. The board restarts: enter DFU
   again and reconnect.
2. Write your backup the way the flashing guide writes GaggiMate, with `gaggiuino-controller-flash.bin` at
   `0x08000000`.

With the command-line tool:

```
STM32_Programmer_CLI -c port=usb1 -ob displ                  # shows SWAP_BANK : 0x1? then:
STM32_Programmer_CLI -c port=usb1 -ob SWAP_BANK=0            # and re-enter DFU
STM32_Programmer_CLI -c port=usb1 -w gaggiuino-controller-flash.bin 0x08000000 -v
STM32_Programmer_CLI -c port=usb1 -ob displ                  # compare with gaggiuino-controller-option-bytes.txt
```

For the screen, open the [screen flasher](https://alex-zhouziheng.github.io/gaggiuino-to-gaggimate/), choose your
saved 16 MiB `.bin` under **Restore a backup** and click **Restore backup**. Confirm the erase and select the CH340 port.
Leave the cable connected until verification finishes.

For the command-line fallback:

```
python -m esptool --chip esp32s3 -p COM3 -b 921600 erase-flash
python -m esptool --chip esp32s3 -p COM3 -b 921600 write-flash 0x0 gaggiuino-screen-flash.bin
```

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Screen stuck on "waiting for controller" | Link wiring: the link is on the screen's UART1 connector, not the 1.25 mm connector. Or the controller is not running: check its USB log. |
| Screen shows "Temperature error" | Thermocouple fault or over-temperature latched (error 4). Fix the cause, then power-cycle. |
| Pump never starts, log shows `qualified=0` on mains | No zero-cross signal on PA0. Check the zero-cross connection of the original harness. |
| Pump stops mid-shot, log shows `valid=0` for pressure | The pressure reading left 0.25–5.25 V. Check the transducer connection and its 5 V supply. |
| Controller resets with `BOR=1` | Supply dip, usually a weak USB port while the screen is powered from J1. |
