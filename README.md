# FM1-UNBRICK · M-VAVE FM-1 recovery guide

[На русском](README.ru.md) · [Wiring diagram](docs/assets/wiring.svg) · [M-Flasher guide](https://jvitkauskas.github.io/m-apps/flasher/guide/)

> [!IMPORTANT]
> **Already seeing `4C4A:8057` or `WL82 UBOOT1.00`?** Leave the FM-1 on, cancel any Windows prompt to format or initialize a disk, and [back up the instrument](#backup). Skip the ESP8266.

After a failed firmware update, our FM-1 had a blank screen and Windows could no longer see it. We used an ESP8266 to get it into download mode, then wrote stock V15 with M-Flasher over a regular USB data cable. This community guide documents **one successful recovery** on Windows 11 with the stock bootloader and a 1 MiB UC25HQ80 flash chip (`0xB36014`).

**Get the files** — Choose **Code → Download ZIP** on GitHub and extract the whole archive. Open `docs/index.html` for the illustrated English/Russian guide offline. Download the external tools and firmware separately using the links below.

## 1. Check USB before building anything

Fully charge the FM-1. Close music apps, M-UPGRADE and browser tabs using MIDI. Test the cable and PC port by transferring a file from a phone. A charging light alone tells you nothing about data.

For an optional read-only USB log, install [Python 3 for Windows](https://www.python.org/downloads/windows/). Open the extracted folder containing [Watch_FM1.py](Watch_FM1.py), type `powershell` in the File Explorer address bar, press Enter and run

```powershell
py .\Watch_FM1.py
```

`Ready` means the watcher is listening. It can miss brief events or report partial coverage. You can also check **Device Manager → Properties → Details → Hardware Ids** for the newly connected device.

1. Connect the switched-off FM-1 directly to the PC. Turn it on with no buttons pressed. If it hangs, wait up to two minutes.
2. If it responds, try **DOWNLOAD MODE** in [M-Flasher](https://jvitkauskas.github.io/m-apps/flasher/). On running Felucca or SLOOP firmware, try holding **OCT− and OCT+** together for five seconds.
3. If it still won't start, try switching it on while holding **OCT−**. If the regular update screen appears, follow [Firmware Hub rescue](https://thefirmwarehub.com/tools/rescue/) and skip the ESP.
4. For a repeated startup crash, some firmware supports [automatic recovery](https://fm1-dev.github.io/wiki/Recovery.html). Try two cycles of ten seconds on, then off. On the third start, leave it on and check USB.

**Stop these attempts as soon as download mode appears. Never cycle power during a write.**

| What Windows sees | Next step |
| --- | --- |
| `4C4A:8057` or `WL82 UBOOT1.00` | Keep the FM-1 on and [back it up](#backup). |
| Another USB ID | [Identify the mode](https://fm1-dev.github.io/wiki/Recovery.html) before proceeding. Leave the ESP disconnected. |
| No USB device even with a second known-good cable and port | Consider the [FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter) or the experimental setup below. |

## 2. Build the ESP8266 adapter only if needed

> [!WARNING]
> Wiring errors can damage both devices. Unplug all power and disconnect the FM-1 before wiring or measuring. Stop here if you cannot verify the USB-C contacts with a multimeter.

You’ll need a **NodeMCU 1.0 ESP8266**, a breadboard, jumpers, **four 220 Ω resistors**, a multimeter and a passive USB-C plug breakout exposing D+, D− and GND. Keep two intact data cables handy, Micro-USB for the ESP and USB-C for the FM-1. Do not substitute a 5 V Arduino Uno or Mega.

![Each data path has two 220 Ω resistors. D5 drives the D2 and D+ node, D6 drives the D1 and D− node. GND uses row 53. Leave VBUS isolated.](docs/assets/wiring.svg)

Each numbered breadboard row connects A–E on one side and F–J separately across the gap. Each resistor spans two rows. Use the **D labels printed on the NodeMCU**.

| Signal | ESP output | Resistor 1 | Resistor 2 | ESP input | USB-C plug |
| --- | --- | --- | --- | --- | --- |
| D+ | D5 → A40 | B40–B45 | C45–C50 | D2 → A50 | D+ → E50 |
| D− | D6 → J40 | G40–G45 | H45–H50 | D1 → J50 | D− → F50 |
| Ground | GND → A53 | — | — | — | GND → C53 |

- Check each resistor before assembly. Two in series give **440 Ω per data path**.
- Use a labeled mating breakout to check continuity to the **actual USB-C plug**. Check for shorts between every pair of D+, D−, GND and VBUS. Wire colors and tests on a cut-off USB-A end cannot prove this pinout.
- Connect **only D+, D− and GND**. Insulate VBUS (+5 V) and every unused lead separately. Leave VIN, 3V3 and breadboard power rails disconnected. D1 and D2 connect directly to the data lines and can be damaged by 5 V.
- Never plug a cut USB-A cable into the PC. Never connect the FM-1 data lines to the ESP and PC at the same time.

## 3. Install the sketch and check the breadboard

**Keep the adapter’s USB-C plug free for this entire step.** Connect only the NodeMCU to the PC over Micro-USB.

1. Install [Arduino IDE](https://www.arduino.cc/en/software/). In **Preferences → Additional Boards Manager URLs**, add `https://arduino.esp8266.com/stable/package_esp8266com_index.json`.
2. In **Boards Manager**, install **esp8266 by ESP8266 Community** version `3.1.2`. Select **NodeMCU 1.0 (ESP-12E Module)** and its COM port. If the port is missing and your board uses a CP2102, install the [Silicon Labs driver](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers).
3. Open [FM1_Four_V2.ino](FM1_Four_V2/FM1_Four_V2.ino) and select **Upload**. This replaces the program on the ESP. Open **Serial Monitor** and select **115200 baud** and **New Line**.
4. Leave the USB watcher running. Plug the intact FM-1 cable into a spare PC port, leaving its other end free. Read all of step 4 before sending `BENCH` in Serial Monitor.

A passing result looks like this

```text
FREE 11=32/32   AFTER LOW 00=32/32
BENCH PASS. Local paths only. Cable, ground and power NOT verified.
```

The `FREE 11` count can vary from 0 to 32. **BENCH PASS** checks only the local signal paths. It cannot confirm USB pinout, ground, power, VBUS isolation or resistor values. If you see `STOP` here, keep the FM-1 disconnected.

## 4. Make one attempt to enter download mode

After `BENCH PASS`, you have **120 seconds** to send one command. Resetting the ESP or sending any other command cancels the attempt. If time runs out, disconnect the adapter from the FM-1 and switch the instrument off before another `BENCH`.

1. Type `VERIFIEDON` in Serial Monitor. **Wait before pressing Enter.**
2. With the charged FM-1 off and disconnected from the PC, plug the verified adapter into it.
3. **Switch on the FM-1**, then immediately press Enter. The sketch cannot sense power. Never send this command to an unpowered FM-1.

| Serial Monitor | What to do |
| --- | --- |
| `SWAP NOW` | Keep the FM-1 on. Fully unplug the adapter, then immediately connect the intact USB data cable from the PC. |
| `STOP SYNC_RELEASE … want=10 got=00` | Unplug the adapter first. In our case we left the FM-1 on, connected the intact PC cable immediately and checked for a new USB ID. |
| Any other `STOP` or `IDLE` | Disconnect the adapter, power off the FM-1 and save the message. Do not repeat blindly, swap wires or remove resistors. |

Our ESP reported `STOP SYNC_RELEASE round=515 bit=16 want=10 got=00`. A loose connection can produce a similar result. **Only Windows detecting `4C4A:8057 UBOOT / ROM mode` after the cable swap confirmed download mode.** Stop if you cannot confirm it. Disconnect power immediately if anything overheats or reports overcurrent.

<a id="backup"></a>

## 5. Back up the whole FM-1

The FM-1 should now be on, connected directly to the PC with the intact data cable. Set the ESP adapter aside. **Cancel every Windows format or initialize prompt.**

1. Download [M-Flasher for Windows](https://jvitkauskas.github.io/m-apps/flasher/), extract the ZIP and run `M-Flasher.exe`. We used `0.13.0`.
2. Confirm **FM-1** and **USB CONNECTED · DOWNLOAD MODE**. If asked **INSTALL M-BOOTLOADER?**, choose **NO** to keep the stock bootloader.
3. Select **BACKUP FULL FLASH → SAVE FULL BACKUP** and wait for **Backup saved**. Check for a 1 MiB `.bin` file and its matching `.json`. Keep both private and together.

The backup may contain broken firmware, but it preserves data specific to your instrument. **If the backup fails, do not write anything.**

## 6. Restore stock V15 and verify

Download [FM-1_015.fwsc from M-VAVE](https://raw.githubusercontent.com/m-vave/fm1_open/b178ac43c25f010c60a878056fb5331fe693fd62/sdk/firmware/FM-1_015.fwsc). Open PowerShell in its folder and check the entire file.

```powershell
Get-FileHash .\FM-1_015.fwsc -Algorithm SHA256
```

The 699,956-byte file should have this SHA-256 hash. Ignore letter case and stop if any digit differs.

```text
db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a
```

1. In M-Flasher, choose **FLASH FIRMWARE → CHOOSE FILE**, select `FM-1_015.fwsc` and click **REVIEW & FLASH**. Leave **RESTORE FULL FLASH** and **FLASH BOOTLOADER** alone.
2. Check the plan against our V15 recovery — `FM-1_015`, **143 sectors (572 KiB)**, `0x04000–0x92FFF`. If the model, range or sector count differs, or a compatibility warning appears, select **CANCEL** and investigate.
3. Choose **WRITE 143 SECTORS**. Keep the cable connected and power on through **WRITE** and **VERIFY**. Wait for **DONE** without errors.
4. Close M-Flasher, unplug the cable and switch the FM-1 off. Wait ten seconds, then start it normally. Test the screen, buttons and audio. Check that a saved setting survives another restart.

If everything works, save a separate full backup of the working unit. Recovery is complete. Installing SLOOP from [Firmware Hub](https://thefirmwarehub.com/) is optional. Check flash-chip support before changing firmware again.

### Further reading

[FM-1 recovery options](https://fm1-dev.github.io/wiki/Recovery.html) · [Transporter protocol](https://github.com/kurogedelic/FM-1-transporter/blob/main/docs/PROTOCOL.md) · [Pico 2 W recovery notes](https://github.com/ip2k/lunar-modulator/blob/main/docs/17-pico2w-recovery.md) · [Run the software tests](tests/README.md)

### Licenses

© 2026 G-ERA. The code is available under [MIT](LICENSE). The guide text and wiring diagram are available under [CC BY 4.0](LICENSES/CC-BY-4.0.txt). Third-party tools and firmware keep their own terms. See [how to give credit](COPYING.md).
