# Flashing GaggiMate onto a Gaggiuino Gen3 machine

Two boards get new firmware: the controller (Gaggiuino PCB v3.0 with its STM32U585 Black Pill) and the Sunton
ESP32-8048S043C screen. Each tool saves a backup of the Gaggiuino firmware first; keep both files, they are the only
way back.

**Before you start:** unplug the machine from the mains and keep it unplugged until both boards are flashed. Take the
boards out far enough to reach their USB ports.

You need:

- [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) (free; ST asks you to sign in
  before the download). It installs the Windows USB driver too.
- `gaggimate-gaggiuino-controller-dev.bin` from the latest [release](../../../releases).
- Desktop Chrome or Edge for the screen.

## Controller: STM32CubeProgrammer

1. **Bootloader.** Connect the Black Pill's USB-C port to the computer. Hold **BOOT0**, tap **NRST**, release BOOT0
   half a second later.
2. **Connect.** In STM32CubeProgrammer, top right: choose **USB**, press the refresh button next to **Port** until
   **USB1** appears, press **Connect**. No USB1? The board is not in the bootloader: repeat step 1.
3. **Back up.** Open **Memory & File editing** (the pencil icon on the left). **Address** `0x08000000`, **Size**
   `0x200000`, press **Read**. Then use the arrow next to **Read**, **Save As…**, and save
   `gaggiuino-controller-flash.bin` (exactly 2,097,152 bytes).
4. **Flash.** Open **Erasing & Programming** (the download-arrow icon). **Browse** to
   `gaggimate-gaggiuino-controller-dev.bin`, **Start address** `0x08000000`, tick **Verify programming**, press
   **Start Programming**. The progress bar runs twice, write then verify; wait until the log reports success.
5. **Start.** Press **Disconnect** and tap **NRST**.

## Screen: browser flasher

1. **Connect.** Unplug the screen from the controller and connect its USB port to the computer.
2. Open the **[screen flasher](https://alex-zhouziheng.github.io/gaggiuino-to-gaggimate/)** in Chrome or Edge.
3. **Back up.** Press **Save screen backup** and choose the CH340 port. It takes several minutes and downloads
   `gaggiuino-screen-flash.bin` (exactly 16,777,216 bytes).
4. **Check.** Press **Check screen**. If the page reports the screen as locked, stop here (see below).
5. **Flash.** Press **Install GaggiMate**, choose the port, confirm. Keep the cable in until it says it is done.
6. **Wi-Fi.** After the restart the screen opens a "GaggiMate" Wi-Fi network; connect to it and set up Wi-Fi at
   http://4.4.4.1/. Note the screen's IP address.

**Locked screens cannot be converted.** Screens bought from an approved Gaggiuino supplier may have flash encryption
or secure boot switched on in the chip. Writing GaggiMate to such a screen would brick it, so the flasher refuses to.
Screens without either work. Only one unlocked screen has been tested.

No port in the list? Install the CH340 driver. The browser flasher is new and has not yet run against a real screen;
the command line below works too.

## Next

Put the boards back and reconnect the harness exactly as it was. **Before you plug in the mains**, go through
[After flashing](gaggiuino-after-flashing.md): the checks without mains, the first run, wireless updates and how to go
back to Gaggiuino.

<details>
<summary>Command line instead</summary>

Controller (`STM32_Programmer_CLI`, in the bootloader; close the STM32CubeProgrammer window first):

```
STM32_Programmer_CLI -c port=usb1 -u 0x08000000 0x200000 gaggiuino-controller-flash.bin
STM32_Programmer_CLI -c port=usb1 -ob displ > gaggiuino-controller-option-bytes.txt
STM32_Programmer_CLI -c port=usb1 -w gaggimate-gaggiuino-controller-dev.bin 0x08000000 -v
```

Screen (`pip install esptool`, version 4.8 or later; replace `COM3` with the CH340 port; esptool 4 spells the commands
`read_flash`, `erase_flash`, `write_flash`). Check the lock first: in the `summary` output, `SPI_BOOT_CRYPT_CNT` must
be 0 and `SECURE_BOOT_EN` must be off. Otherwise stop.

```
python -m espefuse --chip esp32s3 -p COM3 summary
python -m esptool --chip esp32s3 -p COM3 -b 921600 read-flash 0 0x1000000 gaggiuino-screen-flash.bin
python -m esptool --chip esp32s3 -p COM3 -b 921600 erase-flash
python -m esptool --chip esp32s3 -p COM3 -b 921600 write-flash 0x0 gaggimate-gaggiuino-display-sunton8048-merged.bin
```

</details>
