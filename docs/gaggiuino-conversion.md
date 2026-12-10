# Converting a Gaggiuino Gen3 machine to GaggiMate

This guide moves a machine that runs Gaggiuino on the Gaggiuino PCB v3.0 controller and the Sunton 8048S043C screen to
GaggiMate firmware. The hardware and wiring stay as they are.

Read the whole guide before you start. You work on a machine that switches mains voltage.

## Status

The port has run on one machine: a Gaggia Classic Pro, 230 V / 50 Hz, with the standard Gaggiuino Gen3 harness and
the Gaggiuino board's own pressure transducer and thermocouple.

| Area | State |
|---|---|
| Boiler PID, thermocouple, over-temperature and thermocouple-fault shutdown | Tested on mains |
| Zero-cross detection and pump phase control | Tested on mains: 50 Hz qualified, gate fired every half cycle at 100 % |
| Pressure profiles | Tested with a shot: 8.6 bar target held at 8.2–8.9 bar |
| Brew and steam switches | Tested. The third switch input (hot water) is unused on a Gaggia Classic Pro and stays idle |
| Screen ↔ controller link on the original harness | Tested |
| Wireless log, controller and screen updates, controller rollback | Tested |
| Steam mode held at 145 °C for a full steaming | **Not tested yet** |
| Service build (`controller-gaggiuino`, no logging) | Builds; **only the development build has run on mains** |
| 60 Hz mains, 120 V machines, other machines | **Not tested.** 60 Hz is handled in code but has never run |
| Output levels during cold power-up and brown-out (needs an oscilloscope) | **Not measured.** Boiler and pump outputs were measured off in reset and in DFU |
| Pressure transducer calibration | Nominal curve, 0.5–4.5 V over 0–12 bar. Idle zero read 0.15–0.22 bar. Not compared with a gauge |

Every hardware fact that has not been proven is marked `// UNVERIFIED:` in the source. The full list is in
[gaggiuino-bring-up.md](gaggiuino-bring-up.md#hardware-details-awaiting-verification).

## What you need

- The machine with its working Gaggiuino Gen3 installation (Gaggiuino PCB v3.0 with the STM32U585 Black Pill, Sunton
  8048S043C screen).
- A computer with USB, a USB-C cable for the Black Pill and a cable for the screen's USB port.
- [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) (the examples use its
  command-line tool `STM32_Programmer_CLI`).
- Python 3 with `pip install esptool` (version 4.8 or later; the examples use esptool 5 command names, which in
  esptool 4 are spelled with underscores: `read_flash`, `write_flash`, `erase_flash`).
- The firmware from the [releases](../../../releases), or your own build.
- A multimeter is useful but not required.

Gaggiuino's controller firmware cannot be downloaded from this repository. Back up your own before you flash anything
(step 1); it is the only way back.

## 1. Back up Gaggiuino

Unplug the machine from the mains for all of steps 1–3. Take the controller board and the screen out far enough to
reach their USB ports.

### Controller

1. Connect the Black Pill's USB-C port to the computer.
2. Enter the bootloader: hold **BOOT0**, tap **NRST**, release **BOOT0**. The board shows up as "DFU in FS Mode".
3. Save the whole flash and the option bytes:

   ```
   STM32_Programmer_CLI -c port=usb1 -u 0x08000000 0x200000 gaggiuino-controller-flash.bin
   STM32_Programmer_CLI -c port=usb1 -ob displ > gaggiuino-controller-option-bytes.txt
   ```

   The flash file must be exactly 2,097,152 bytes. Keep both files somewhere safe.

If `-c port=usb1` reports "Target device not found" while the GUI can see the board, close the GUI first: only one
program can hold the DFU connection.

### Screen

Connect the screen's USB port. It appears as a CH340 serial port (`COM3` below; use yours):

```
python -m esptool --chip esp32s3 -p COM3 -b 921600 read-flash 0 0x1000000 gaggiuino-screen-flash.bin
```

The file is 16 MiB.

## 2. Flash the controller

Still in DFU mode (BOOT0 + NRST again if you reset it):

```
STM32_Programmer_CLI -c port=usb1 -w gaggimate-gaggiuino-controller-dev.bin 0x08000000 -v
```

Wait for "Download verified successfully", then tap **NRST** without BOOT0.

Use the development build (`-dev`) while you commission the machine. It writes a diagnostic log, which you can read
over USB now and over Wi-Fi later. Switching to the service build is a wireless update once everything works.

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

## 3. Flash the screen

The release has a merged image that starts at address 0. Erase first, so nothing of Gaggiuino's flash layout remains:

```
python -m esptool --chip esp32s3 -p COM3 -b 921600 erase-flash
python -m esptool --chip esp32s3 -p COM3 -b 921600 write-flash 0x0 gaggimate-gaggiuino-display-sunton8048-merged.bin
```

If esptool cannot connect, hold the screen's **BOOT** button, tap **RST**, release BOOT and try again.

After a restart the screen shows GaggiMate. Set up Wi-Fi the way GaggiMate describes it: until the screen has a
network it opens a "GaggiMate" access point, with its setup page at http://4.4.4.1/ (see
[gaggimate.eu](https://gaggimate.eu/)). Note the screen's IP address: the web interface and the wireless tools use it.

## 4. Check both boards together, still without mains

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

## 5. First run on the mains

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

## 6. Wireless maintenance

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
pre-releases, and this path has not been tried on a machine yet; `scripts/gaggiuino_tools.py` is the tested way.

**On v1.10.0-gaggiuino.1, do not press "Update".** That version still checks upstream GaggiMate, whose images are for
other screens: the controller rejects an image that is not for the STM32, but the screen would need a USB flash to
recover. Update to a later version with `ota-display` first.

## 7. Going back to Gaggiuino

Unplug the machine from the mains.

Controller, in DFU mode (BOOT0 + NRST):

1. Check the bank setting: `STM32_Programmer_CLI -c port=usb1 -ob displ`. GaggiMate's wireless updates toggle the
   option `SWAP_BANK`. If it shows `SWAP_BANK : 0x1`, set it back first:
   `STM32_Programmer_CLI -c port=usb1 -ob SWAP_BANK=0`, then re-enter DFU.
2. Write your backup: `STM32_Programmer_CLI -c port=usb1 -w gaggiuino-controller-flash.bin 0x08000000 -v`.
3. Compare `-ob displ` with your saved `gaggiuino-controller-option-bytes.txt`. They should match.

Screen:

```
python -m esptool --chip esp32s3 -p COM3 -b 921600 write-flash 0x0 gaggiuino-screen-flash.bin
```

## Known issues

- **Screen layout:** the upstream GaggiMate layout is used unchanged on the 800×480 panel. It works but is not laid out
  for this screen.
- **Image jitter:** the picture shifts briefly whenever the screen writes to its flash, for example at the start and
  end of a shot. Cosmetic only.
- **Bluetooth scale + phone:** starting a brew from the phone or browser while a Bluetooth scale is connected can
  restart the screen (an upstream GaggiMate scale-driver crash). Start brews from the screen or the brew switch.
- **Pressure display:** readings are clamped to 12.0 bar, the transducer's nominal range. The OPV on the test machine
  opened at about 13 bar.
- **Unplugged pressure sensor:** an open J6 input floats at about 0.6 V, inside the valid window, so a disconnected
  sensor is not detected as a fault.
- **Update button on v1.10.0-gaggiuino.1:** it points at upstream GaggiMate; see section 6.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Screen stuck on "waiting for controller" | Link wiring: the link is on the screen's UART1 connector, not the 1.25 mm connector. Or the controller is not running: check its USB log. |
| Screen shows "Temperature error" | Thermocouple fault or over-temperature latched (error 4). Fix the cause, then power-cycle. |
| Pump never starts, log shows `qualified=0` on mains | No zero-cross signal on PA0. Check the zero-cross connection of the original harness. |
| Pump stops mid-shot, log shows `valid=0` for pressure | The pressure reading left 0.25–5.25 V. Check the transducer connection and its 5 V supply. |
| Controller resets with `BOR=1` | Supply dip, usually a weak USB port while the screen is powered from J1. |
