# Belema Chemistry Analyzer

Standalone firmware for a benchtop chemistry analyzer built around the
Guition ESP32-4848S040C / XH-S3E (ESP32-S3, ST7701S 480×480 RGB display,
GT911 touch controller). The firmware (`chemistry_test.ino`, v6.0, LVGL
v9.6) drives an AS7343 spectral sensor to measure endpoint and kinetic
colorimetric assays, and presents results on a touch UI with Wi-Fi and
Bluetooth interfaces for external tools.

> **Working on this repo?** Read [`AGENTS.md`](AGENTS.md) first — it is the
> engineering contract (invariants, pin map, build/flash commands, docs
> workflow). Live verification state is in [`docs/STATUS.md`](docs/STATUS.md).

## Documentation map

| File | Contents |
| --- | --- |
| [`AGENTS.md`](AGENTS.md) | Engineering rules, invariants, FQBN, verification checklist |
| [`docs/STATUS.md`](docs/STATUS.md) | What is verified vs not flashed, known issues, next steps |
| [`docs/HARDWARE.md`](docs/HARDWARE.md) | Pin map, bus conflicts, display/touch/sensor/SD details |
| [`docs/UI.md`](docs/UI.md) | LVGL theme palette, helpers, screens, keyboards, memory notes |
| [`docs/SWEEP.md`](docs/SWEEP.md) | Concrete bench-verification sweep tasks and pass criteria |
| [`docs/DEVICE-TODO.md`](docs/DEVICE-TODO.md) | Lab-PC/device-only tasks to run later on the ESP32 hardware |

## Repository layout

| Path                  | Description                                                                 |
| --------------------- | --------------------------------------------------------------------------- |
| `chemistry_test.ino`  | Full standalone firmware (sensor, maths, storage, QC, UI, HTTP/BLE)         |
| `lv_conf.h`           | LVGL v9.6.1 configuration used by the firmware                               |
| `models/model.scad`   | OpenSCAD source for the BELEMA V35 enclosure / cuvette-holder assembly       |
| `docs/`               | Status, hardware and UI reference docs                                       |

## Hardware

- **Main board:** Guition ESP32-4848S040C / XH-S3E (ESP32-S3, 8 MB OPI PSRAM, 16 MB flash)
- **Display:** ST7701S, 480×480 RGB, with GT911 capacitive touch
- **Sensor:** Adafruit AS7343 spectral sensor (I²C, GPIO 2/1)
- **Storage:** microSD over SPI on the onboard slot (CS=42, MOSI=47, MISO=41,
  SCK=48) — calibrations, QC data, measurement and report logs
- **Connectivity:** Wi-Fi access point and BLE peripheral

Pin assignments are documented in [`docs/HARDWARE.md`](docs/HARDWARE.md) and at
the top of `chemistry_test.ino` (section 1, “PINS”).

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
- **Touch UI (LVGL v9, dark theme)** — home, assay, patient, calibration, QC,
  log, result, panel, and report screens with card/tile layout and on-screen
  keyboards for patient ID and QC numeric entry (see [`docs/UI.md`](docs/UI.md)).
- **HTTP API** on the device's Wi-Fi AP: `/status`, `/calculate`,
  `/setBlank`, and `/assays`.
- **BLE interface** (Nordic-UART-style service
  `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`) accepting the same style of
  commands for remote control and result export.

## Running a test

**Before anything else**, the sensor must be detected: the Home status line shows
`Sensor: OK` and the boot log (`COM4`, 115200) includes `[SENSOR] AS7343 ready`.
On the current board the scan finds no AS7343 on I²C (`[SENSOR] ... scan: none`), so
the Home line shows `Sensor: NO`, Blank fails, and Sample reports `NO SENSOR` until the
sensor wiring/power is fixed (see `docs/HARDWARE.md`: SDA→GPIO2, SCL→GPIO1, VIN→3V3,
GND).

1. **Blank** — select the assay, put the blank cuvette in the holder and tap **Blank**
   (Home or Calibration). The Home status line must show `Blank: OK`.
2. **Standard** — put the assay's standard in the holder and tap **Standard**. This stores
   the calibration for the active assay. Creatinine and CO₂ use the ratio method and
   require a valid Standard (positive ΔA) before a numeric result can be produced; a
   failed Standard is rejected and does not overwrite the previous calibration.
3. **Sample** — put the sample in the holder and tap **Sample**. Kinetic assays
   (creatinine, CO₂, AST/ALT, ALP, GGT, amylase, lipase) show an Analysis screen with an
   elapsed-seconds countdown and live chart while readings are taken.
4. **Result** — the Result screen shows the value, unit, reference range and
   NORMAL/LOW/HIGH badge; **Done** returns Home. If prerequisites are missing, the screen
   shows `NO SENSOR`, `NO BLANK` or `NO STANDARD` with an instruction instead of `0.00`.

Calibration, QC, logs and reports persist only when a FAT32 microSD card is detected
(`SD: OK` on Home). Without a card, repeat Blank → Standard after every power-up.

## Data files on SD card

| File                | Contents                         |
| ------------------- | -------------------------------- |
| `/calibration.json` | Per-assay calibration factors    |
| `/qc.json`          | QC targets and history           |
| `/measurements.csv` | Individual measurement log       |
| `/reports.csv`      | Completed panel reports          |

## Building and flashing

1. Install the ESP32 core for the Arduino IDE (or PlatformIO) and select
   an ESP32-S3 target matching the Guition board.
2. Install the required libraries:
   - LVGL **v9.6.x** — place `lv_conf.h` next to the `lvgl` folder, or
     define `LV_CONF_INCLUDE_SIMPLE` and add this directory to the
     include path.
   - `Arduino_GFX_Library` (display)
   - `Adafruit AS7343` (sensor)
   - `ArduinoJson`
3. Open `chemistry_test.ino` and upload to the board. Exact FQBN (keep
   `USBMode=default,CDCOnBoot=default` so GPIO19 stays free for touch) and CLI
   examples are in [`AGENTS.md`](AGENTS.md#5-build-flash-and-monitor).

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

- The firmware starts a Wi-Fi AP named `Belema Chemistry Analyzer` and
  advertises the same BLE name. The AP password is set in
  `chemistry_test.ino` (`AP_PASSWORD`) — change it before deploying a device
  anywhere beyond a bench test.
- The latest build (AS7343 raw-register map, `NO SENSOR`/`NO BLANK`/`NO STANDARD`
  guards, I2C scan) is uploaded to the board; boot logs show the AS7343 is not
  responding on I²C (SDA=2/SCL=1 scan empty), so no real measurement is possible yet.
  See [`docs/STATUS.md`](docs/STATUS.md) for the wiring checklist and live state.
- Assay wavelengths, reference ranges, and calibration constants live in
  the `ASSAYS[]` table in the firmware; verify them against your reagents
  and standards before relying on results.
