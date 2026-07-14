# Setup

Step-by-step build for Lens Canary. See [README.md](./README.md) for what it
does and why.

## Quick Start (no soldering)

Prove the whole thing in software first. The hard part — detection — can be
validated with nothing but the board and a USB-C cable. No breadboard, buzzer,
battery, or soldering iron required.

1. **Toolchain only.** Do §3 (Toolchain) below. Plug the Beetle into USB-C. Upload
   the built-in **File -> Examples -> 01.Basics -> Blink**, changing `LED_BUILTIN`
   to pin `10`. If the onboard LED blinks, your toolchain, cable, and board all work.
   (If the LED is on and blinks *off*, it's wired active-low — harmless, just
   inverted. Same applies to the detector's LED indicator.)

2. **Flash the detector.** Upload `lens_canary.ino` and open Serial Monitor at
   115200. It prints every hit and flashes the onboard LED — no buzzer needed to
   confirm it works.

3. **Test with a device you own.** You likely don't have Meta glasses on hand, so
   borrow Apple's signature: Apple devices constantly broadcast BLE adverts with
   company ID `0x004C`. Temporarily add it to the watch list in the sketch:

   ```cpp
   const uint16_t TARGET_IDS[] = { 0x01AB, 0x058E, 0x0D53, 0x03C2, 0x004C };
   ```

   Reflash, and any nearby iPhone/Mac/AirPods triggers the serial print + LED. That
   proves the entire detection pipeline end-to-end. **Remove `0x004C` when done.**

4. **(Optional) See the radio for real.** Install **nRF Connect** (free,
   Android/iOS) to view raw BLE advertisements and their company IDs live.

At this point the project fundamentally works. Everything below is just packaging:
solder the included header strip onto the Beetle, then add the buzzer, button, and
battery.

## 1. Prep the hardware

Two things to handle before wiring:

- **The Beetle ESP32-C3 needs its headers soldered on.** Its pads are 0.1"-spaced
  but bare. A 2.54 mm 8-pin header strip **is included in the DFR0868 box** — solder
  it on to use the breadboard + male-male DuPont cables. (Alternatively, solder wires
  directly for a smaller final build.) The box also includes a snap-on **expansion
  board** (M0027.00725) that breaks out extra power pins and a GDI display connector;
  it's optional for this project.
- **Check the buzzer module's connector.** The generic active buzzer module usually
  has 3 *male* pins (S/Signal, VCC, GND) — plug those into the breadboard, then
  jumper to the Beetle. If yours is a Gravity-style keyed module, you'll need a
  female-female Gravity cable instead of the male-male DuPonts.

## 2. Wiring

Pins are chosen to avoid the ESP32-C3 strapping pins (GPIO2, GPIO8, GPIO9).

| From            | To Beetle pad | Notes |
|-----------------|---------------|-------|
| Buzzer **VCC**  | `3V3`         | |
| Buzzer **GND**  | `GND`         | |
| Buzzer **S**    | `GPIO1`       | signal |
| Button leg 1    | `GPIO3`       | uses internal pull-up |
| Button leg 2    | `GND`         | |
| LiPo **+**      | `BAT` pad     | **solder**, check polarity |
| LiPo **-**      | `GND` pad     | **solder** |

The onboard LED (GPIO10) is used as a silent visual indicator.

### Battery / charging

The Beetle has an onboard **TP4057** charger. Once the LiPo is soldered to BAT/GND,
it charges whenever USB-C is plugged in — no separate charger needed. **Verify LiPo
polarity before soldering**; a reversed connection can damage the board or be unsafe.

## 3. Toolchain

1. Install **Arduino IDE 2.x**.
2. **Boards Manager** (left sidebar) -> search `esp32` -> install **esp32 by
   Espressif Systems** (the ~3.x package; it lists "ESP32 Dev Board, ESP32-C3 Dev
   Board, ..."). **Do not** install "Arduino ESP32 Boards by Arduino" — that one only
   supports Arduino's own Nano ESP32, not the Beetle. It's a large download; allow a
   few minutes.
3. Select board: **Tools -> Board -> esp32 -> ESP32C3 Dev Module** (use this if
   "DFRobot Beetle ESP32-C3" isn't listed — it works fine).
4. **Tools -> Port** -> select the board's port. On macOS it appears as
   `/dev/cu.usbmodemXXXX`. If the port doesn't show up, the cable may be charge-only
   (use a data cable) or the IDE port list is stale (quit and reopen Arduino IDE).
5. **Tools -> USB CDC On Boot -> Enabled.** This is the single most important setting
   on the C3: with it *disabled*, `Serial` is routed to the physical UART pins instead
   of USB, and the Serial Monitor stays completely blank no matter what. After
   changing it you must re-upload.

> "Select a board and port" in the Serial Monitor means the **port** (not just the
> board) is unset — set it in step 4. Selecting the board alone does not clear it.

No extra BLE library needed — the scanner uses the BLE library bundled with the
ESP32 core.

## 4. Flash

1. **File -> Open** ->
   [`firmware/lens_canary/lens_canary.ino`](./firmware/lens_canary/lens_canary.ino).
   The `.ino` must stay inside a folder of the same name (`lens_canary/`) — the IDE
   requires this.
2. Click the **-> (right-arrow) Upload** button in the top-left toolbar (the ✓ next to
   it is Verify/compile-only), or press **Cmd+U**. First compile takes a minute or two;
   the status bar shows Compiling -> Uploading -> "Done uploading."
3. The C3 has USB-Serial-JTAG and should flash without pressing any button. If upload
   fails, force bootloader mode: hold **BOOT (GPIO9)**, tap **RESET**, release BOOT,
   then upload again.

## 5. Test and verify

Open Serial Monitor at **115200 baud**. With `#define DEBUG 1` (the default in the
sketch) you get a startup banner, a per-scan heartbeat, and a line for every BLE
device seen — this confirms the board is alive and scanning even before any match:

```
=== Lens Canary booting ===
Scanning for smart glasses...
  seen companyID=0x004C RSSI=-57 dBm
[heartbeat] scan done, 56 advert(s) with mfr data this pass
Smart glasses nearby! companyID=0x004C RSSI=-59 dBm
```

How to read it:

- **`seen companyID=0x....`** — every advertiser nearby. Non-target IDs (e.g. `0x05A7`
  Sonos, `0x0075` Samsung) are logged but ignored.
- **`[heartbeat] ... N advert(s)`** — proof the scan loop is running. `0` means nothing
  nearby is advertising manufacturer data (wake a phone / toggle Bluetooth).
- **`Smart glasses nearby!`** — a target ID matched above the RSSI threshold (and the
  buzzer/LED fire). RSSI ~`-30` = on top of the board; ~`-90` = far away.

Test it with the Apple signature (`0x004C`) as in the Quick Start, then switch to real
detection.

### Switch from test mode to production

Two one-line edits in the sketch:

1. Remove `0x004C` from `TARGET_IDS` (otherwise every nearby Apple device fires it).
2. Set `#define DEBUG 0` to silence the per-device log, leaving only real
   `Smart glasses nearby!` alerts.

Tip: keep test mode on until the buzzer is wired — the constant Apple hits are a handy
way to confirm the buzzer and LED actually fire. Then flip both and re-upload.

### Tuning knobs

- **Buzzer sounds constantly and silences on detection?** Your module is active-low —
  swap the `HIGH`/`LOW` writes on `BUZZER_PIN` in the firmware.
- **`RSSI_THRESHOLD`**: raise (e.g. `-60`) for close-range only; lower (e.g. `-85`)
  for more sensitivity and more false alarms.
- **Button** toggles mute (LED still flashes when muted).

### Serial Monitor shows nothing

- **USB CDC On Boot** is Disabled — set it Enabled (§3.5) and re-upload. Most common cause.
- You didn't re-upload after changing the setting.
- Wrong baud — set the monitor to 115200.
- Garbage characters = baud mismatch (also 115200).
- Try closing/reopening the Serial Monitor, or unplug/replug the board.

## 6. Power / runtime

Active BLE scanning draws ~80-130 mA, so the 400 mAh LiPo gives roughly 3-5 hours.
For a wearable, add a deep-sleep duty cycle (scan a few seconds, sleep a few) to
extend this significantly.
