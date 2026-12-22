# Chemistry Analyser

Standalone firmware for a benchtop chemistry analyser built around the
Guition ESP32-4848S040C (ESP32-S3, ST7701S 480×480 RGB display, GT911
touch controller). The firmware (`chemistry_analyser.ino`, v6.0, adapted
to LVGL v9.6) drives an AS7343 spectral sensor to measure endpoint and
kinetic colorimetric assays, and presents results on a touch UI with
Wi-Fi and Bluetooth interfaces for external tools.

> This README previously contained only the project title. This change is
> documentation-only — no firmware behaviour is modified.

## Repository layout

| Path                  | Description                                                                 |
| --------------------- | --------------------------------------------------------------------------- |
| `chemistry_analyser.ino` | Full standalone firmware (sensor, maths, storage, QC, UI, HTTP/BLE)     |
| `lv_conf.h`           | LVGL v9.6.1 configuration used by the firmware                            |
| `models/model.scad`   | OpenSCAD source for the BELEMA V35 enclosure / cuvette-holder assembly    |

## Hardware

- **Main board:** Guition ESP32-4848S040C (ESP32-S3)
- **Display:** ST7701S, 480×480 RGB, with GT911 capacitive touch
- **Sensor:** Adafruit AS7343 spectral sensor (I²C, GPIO 2/1)
- **Storage:** SD card over SPI — calibrations, QC data, measurement and
  report logs (see below)
- **Connectivity:** Wi-Fi access point and BLE peripheral

Pin assignments for the sensor, SD card, display, and touch controller are
documented at the top of `chemistry_analyser.ino` (section 1, “PINS”).

## Features

- **28 assays** — electrolytes (sodium, potassium, chloride, bicarbonate),
  calcium, magnesium, phosphate, creatinine, urea, uric acid, lipids
  (total cholesterol, HDL, triglycerides), enzymes (AST, ALT, ALP, GGT,
  amylase, lipase, plus AST/ALT “color” lookup variants), bilirubin
  (total/direct), total protein, albumin, haemoglobin, and CO₂
  (kinetic and endpoint). Each assay defines its unit, reference range,
  wavelength, and whether it is endpoint or kinetic.
- **Endpoint and kinetic calculations**, including blank correction and
  per-assay calibration stored on the SD card.
- **Quality control** with Westgard rules applied to multi-level QC entries.
- **Panels** — run a group of assays for one patient ID and keep the combined
  result as a report.
- **Touch UI (LVGL v9)** — home, assay, patient, calibration, result, QC,
  log, panel, and report screens.
- **HTTP API** on the device's Wi-Fi AP: `/status`, `/calculate`,
  `/setBlank`, and `/assays`.
- **BLE interface** (Nordic-UART-style service
  `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`) accepting the same style of
  commands for remote control and result export.

## Data files on SD card

| File                | Contents                         |
| ------------------- | -------------------------------- |
| `/calibration.json` | Per-assay calibration factors    |
| `/qc.json`          | QC targets and history           |
| `/measurements.csv` | Individual measurement log       |
| `/reports.csv`      | Completed panel reports          |

## Building and flashing

1. Install the ESP32 core for the Arduino IDE (or PlatformIO) and select
   an ESP32-S3 target matching the Guition board. For the
   ESP32-4848S040C (16 MB flash / 8 MB PSRAM) use these **Tools** settings:
   - Board: **ESP32S3 Dev Module**
   - PSRAM: **OPI PSRAM**
   - Flash Size: **16MB (128Mbit)**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)** if listed,
     otherwise **Huge APP (3MB No OTA/1FFS)**

   The default 1.25 MB app partition is too small for this firmware
   (LVGL + BLE + Wi-Fi/WebServer) — see “Sketch too big” below. These
   settings must be chosen in the IDE; they cannot be applied from the
   repo alone.
2. Install the required libraries:
   - LVGL **v9.6.x** — place `lv_conf.h` next to the `lvgl` folder, or
     define `LV_CONF_INCLUDE_SIMPLE` and add this directory to the
     include path.
   - `Arduino_GFX_Library` (display)
   - `Adafruit AS7343` (sensor)
   - `ArduinoJson`
3. Open `chemistry_analyser.ino` and upload to the board.

## Troubleshooting

### `file truncated` / `in archive is not an object` during linking (Windows)

If compilation finishes compiling but fails while linking with messages
such as:

```text
ar.exe: …\libraries\BLE\objs.a: error reading BLE2902.cpp.o: file truncated
ar.exe: …\libraries\lvgl\widgets\property\objs.a: error reading lv_bar_properties.c.o: file truncated
ld.exe: …\libraries\WebServer\middleware\objs.a: member …AuthenticationMiddleware.cpp.o in archive is not an object
collect2.exe: error: ld returned 1 exit status
```

the sketch code is not at fault — Arduino's per-sketch build cache under
`%LOCALAPPDATA%\arduino\sketches\<hash>\` contains incomplete object/archive
files, usually because a previous compile was interrupted, two
compiles/uploads ran at the same time, disk space ran out mid-build, or
antivirus locked a `.o`/`.a` file while it was being written. Do **not**
edit the (healthy) `BLE2902.cpp`, LVGL, or WebServer sources named in the
error. Instead, force a clean rebuild:

1. Close the Arduino IDE completely.
2. In File Explorer, open `%LOCALAPPDATA%\arduino\sketches` (type it into
   the address bar or press `Win+R` and enter it) and delete the sketch
   folder named in the error path — e.g.
   `104D3972C2B2CFBAA664FDEA12A27C56`. Deleting the whole `sketches`
   folder also works; the first compile afterwards is just slower.
3. Reopen the Arduino IDE and compile **once**, letting it finish without
   starting a second verify/upload in parallel. Check that the drive has
   several GB free.
4. If the error returns on a clean cache, temporarily exclude
   `%LOCALAPPDATA%\arduino\sketches` from your antivirus real-time
   scanning and rebuild.

### `Sketch too big` / `text section exceeds available space in board`

```text
Sketch uses 1722931 bytes (131%) of program storage space.
Maximum is 1310720 bytes.
```

The code compiled and linked fine — it simply does not fit the
currently selected partition. `1310720` bytes (1.25 MB) is the default
app partition, while this firmware needs roughly 1.7 MB and the board
has 16 MB of flash. Fix by choosing a larger app partition in the IDE
(**Tools → Partition Scheme → 16M Flash (3MB APP/9.9MB FATFS)**, or
**Huge APP (3MB No OTA/1FFS)** if that is what your board definition
lists) together with **Flash Size: 16MB** and **PSRAM: OPI PSRAM** as
described under “Building and flashing”, then compile/upload again.
The first upload after changing the partition scheme also writes the
new partition table. `lv_conf.h` additionally disables a number of
LVGL widgets/demos this UI never uses (calendar, chart, keyboard,
menu, table, tab view, …) to give the sketch more headroom, but the
partition change above is still required.

### `undefined reference to HWCDCSerial / IPAddress / Serial0 / ESP`

```text
undefined reference to `HWCDCSerial'
undefined reference to `vtable for IPAddress'
undefined reference to `IPAddress::IPAddress(unsigned long)'
undefined reference to `Serial0'
undefined reference to `ESP'
```

These are basic ESP32 core symbols every sketch needs (`Serial`,
`WiFi` IP addresses, `ESP` chip info), so a healthy core build can never
leave them undefined on any board setting. The cause is an incomplete
cached core archive: files such as `cores/esp32/IPAddress.cpp`,
`HWCDC.cpp`, `HardwareSerial.cpp`, and `Esp.cpp` are missing from
`core.a` under `%LOCALAPPDATA%\arduino\cores\<hash>\`. This typically
happens when a core rebuild (triggered by changing board settings such
as partition scheme, flash size, or PSRAM) is interrupted or locked by
antivirus part-way through. Fix:

1. Close **all** Arduino IDE windows (the shared core cache is also
   corrupted if two IDE instances compile at the same time).
2. Open `%LOCALAPPDATA%\arduino\cores`, delete the `<hash>` folder
   named in the linker errors (e.g. `ecaf5ca07509f95ae207fc54a94e7b40`),
   and exclude `%LOCALAPPDATA%\arduino` from antivirus real-time
   scanning so the rebuild isn't locked mid-write.
3. Reopen the IDE and compile once. Arduino rebuilds `core.a` from
   source for the current board settings.
4. If the same symbols are still undefined after a clean core rebuild,
   remove/reinstall the `esp32 by Espressif` core in Boards Manager
   (the installed core sources themselves may be damaged), then delete
   the `cores\<hash>` cache again before recompiling.

### `Multiple libraries were found for "SD.h"` (duplicate-library warning)

This warning alone does not fail the build — the output shows which copy
was used (the ESP32 core's `SD` library is the correct one). It appears
because a second folder containing `SD.h` (e.g. a personal
`SD_unused_backup` folder) sits inside an Arduino `libraries` directory.
To silence it and avoid ever picking the wrong copy, move or rename that
backup folder **outside** every `libraries` folder (e.g. onto the
Desktop) rather than merely renaming it in place.

## Enclosure

`models/model.scad` is the parametric OpenSCAD model for the printed
enclosure and cuvette holder (BELEMA V35 full assembly). Open it in
OpenSCAD to inspect or export printable parts; dimensions such as the
overall footprint, cuvette pocket, column pockets, and display/screen
mounts are defined at the top of the file.

## Notes

- The firmware starts a Wi-Fi AP named `Chemistry Analyzer`. The AP
  password is set in `chemistry_analyser.ino` (`AP_PASSWORD`) — change it
  before deploying a device anywhere beyond a bench test.
- Assay wavelengths, reference ranges, and calibration constants live in
  the `ASSAYS[]` table in the firmware; verify them against your reagents
  and standards before relying on results.
