# AGENTS.md — Belema Chemistry Analyzer

Read this first. This file is the working agreement for anyone (human or AI agent)
changing this repository. `README.md` is the user-facing overview; detailed
references live in `docs/`.

## 1. Project at a glance

- **Product:** Belema Chemistry Analyzer — standalone benchtop chemistry analyzer.
- **Board:** Guition ESP32-4848S040C / XH-S3E (ESP32-S3, 8 MB OPI PSRAM, 16 MB flash).
- **User interface:** 480×480 ST7701S RGB display with GT911 capacitive touch, driven by
  LVGL v9.6.x through `Arduino_GFX_Library`.
- **Sensor:** Adafruit AS7343 spectral sensor (I²C).
- **Storage:** FAT32 microSD (calibration, QC, measurement log, reports).
- **Connectivity:** Wi-Fi soft AP + WebServer on port 80, BLE Nordic-UART-style service.
- **Firmware language/toolchain:** Arduino C++ (ESP32 core 3.3.12), `chemistry_test.ino` +
  `lv_conf.h`; Arduino libraries (`lvgl`, `Arduino_GFX_Library`, `Adafruit AS7343`,
  `ArduinoJson`) are installed in the Arduino libraries folder, not vendored here.
- **Repository:** `https://github.com/Belema4/chemistry_analyser.git`, branch `main`.
  The git working tree root is the `chemistry_test/` folder; the sketch is
  `chemistry_test.ino` (folder name matches the sketch name, as Arduino requires).
- **Current state (high level):** hardware bring-up is done — display, touch, branding and
  the watchdog/SD-pin fix were flashed and verified on the device. The dark LVGL UI
  redesign and on-screen keyboards were uploaded (hash verified) but were
  **not yet visually verified** at handoff. See `docs/STATUS.md` for the live checklist.

## 2. Documentation map and Markdown workflow

| File | Purpose | Update when |
| --- | --- | --- |
| `AGENTS.md` | Canonical rules/onboarding for agents and developers (this file). | Engineering workflow, invariants, toolchain or architecture changes. |
| `README.md` | User-facing overview, features, build/flash basics, troubleshooting. | File names, features, user-visible setup change. |
| `docs/STATUS.md` | Verified/unverified state, test evidence, known issues, next steps. | Every flash/test session, bug fix, or scope change. |
| `docs/HARDWARE.md` | Pin map, bus conflicts, panel/touch/sensor timing and init details. | Any pin, peripheral or board-config change. |
| `docs/UI.md` | LVGL theme, helpers, screen layouts, keyboards, memory notes. | Any UI/theme/screen/widget change. |
| `docs/SWEEP.md` | Concrete bench-verification sweeps (tasks, owners, pass evidence) for the handoff. | Sweep scope, order, or pass criteria change. |
| `docs/DEVICE-TODO.md` | Lab-PC/device-only items the cloud agent cannot do (compile/flash/photos/SD/sensor bench/hardware), to execute later on the ESP. | Item added, evidence returned, or item closed. |

**Working with Markdown (team rule):**

1. Documentation is part of the change, not an afterthought. Update the affected `.md`
   file(s) **in the same commit** as the code change.
2. Keep `AGENTS.md` stable and authoritative; put volatile details (test results, next
   steps) in `docs/STATUS.md` and domain facts in the other `docs/` files.
3. Mark claims as **[VERIFIED]** (compiler output, serial log, or observed on device) or
   **[UNVERIFIED]** / **[NOT FLASHED]**. Never upgrade a status without evidence.
4. If `README.md` and code disagree (file names, SSID, pins), fix the docs immediately.
5. Use UTF-8 Markdown, clean code fences, and small tables. No secrets, tokens, or personal
   credentials in docs.
6. Keep the handoff zip in sync when asked: it mirrors the repo (`chemistry_test.ino`,
   `lv_conf.h`, `README.md`, `AGENTS.md`, `docs/`, `models/`), with no `.git`.

## 3. Non-negotiable invariants (do not regress)

- **GPIO26 is the OPI PSRAM chip select** (`CONFIG_SPIRAM_CS_IO 26`). Never assign GPIO26
  to SD, I²C, buttons, or anything else. (This caused an earlier watchdog boot loop.)
- **Keep GPIO19 free for GT911 SDA.** Do **not** flash builds with
  `USBMode=hwcdc` / `CDCOnBoot=cdc` — the native USB CDC/JTAG peripheral claims
  GPIO19/20, which breaks touch. Use `USBMode=default,CDCOnBoot=default`.
- **ST7701S and the SD card share GPIO48 (SCK) and GPIO47 (MOSI).** Initialize the display
  first (`initDisplay()`), then SD at 1 MHz; keep them off GPIO26.
- **Backlight is GPIO38, active HIGH.** Set it HIGH at the very start of `initDisplay()`,
  before `gfx->begin()`, so a panel/peripheral failure is still visible.
- **Display must stay `st7701_type9_init_operations`** (in `Arduino_RGB_Display.h`) with the
  480×480 timing in `docs/HARDWARE.md`; it matches the official
  `ESP32_4848S040_86BOX_GUITION` config in `Arduino_GFX_Library`.
- **GT911 touch:** I²C on `Wire1`, SDA=19, SCL=45, addresses `0x5D` then `0x14`. Point 1
  data at register `0x8150` is `X_L, X_H, Y_L, Y_H` (16-bit little-endian per axis).
  Accept coordinates only in `0..479`; clear status register `0x814E` after reading.
- **Creatinine calculation:** `runKinetic("creatinine")` waits 30 s then reads A30, waits
  90 s then reads A120; ratio =
  `(A120 - A30)_test / (A120 - A30)_standard × 177.0`.
  `stdActivity = 177.0` is set in the `ASSAYS[]` table; `stdDeltaA` comes from the
  Standard calibration and must be > 0. A zero/negative-ΔA Standard, an endpoint
  standard with absorbance ≤ 0, or a Standard with no blank is rejected and not saved.
  `sensorReady` must be true first; `NO SENSOR` is reported when `initSensor()` failed.
  Ratio kinetics (creatinine, CO2) report `NO STANDARD` (not 0.00) until calibrated, and
  every assay reports `NO BLANK` until a blank exists. A 515 nm read must use raw
  register index 8 (`F4`), never index 4 (`VIS_TL_0` Clear) — see the raw map below.
- **AS7343 not detected on I2C (current device state 2026-12-25):** `initSensor()` scans
  `Wire` (SDA=2, SCL=1) and logs ACK addresses; the board currently logs
  `[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: none`, `[SENSOR] probe 0x39 on touch bus
  (SDA=19,SCL=45): err=2`, `[SENSOR] AS7343 begin failed`, `[BOOT] sensor init FAILED`.
  Old code ignored the false return (void `initSensor`), so the failure was hidden.
  With `sensorReady == false`, Sample/QC return `NO SENSOR`, Blank fails without saving.
  Do not chase calculation issues until the scan shows `0x39` and `AS7343 ready`.
- **LVGL tick:** `loop()` must call `lv_tick_inc(now - lastTick)` before
  `lv_timer_handler()`, otherwise timers/animations/touch tight loops stall.
- **Boot flow order in `setup()`:** display init → SD init → load calibration/QC → sensor
  init → build screens → refreshHome/showScreen → Wi-Fi AP → WebServer → BLE. Keep the
  display first and keep UART0 trace lines.
- **Diagnostics go to `Serial0`** (UART0 → CH340 COM4, 115200). `Serial` is USB-OTG and is
  not visible on COM4 with the default build. Don't silently remove `[BOOT]/[DISP]/[SD]/[TOUCH]`
  trace lines while debugging bring-up.
- **Don't edit library sources** to fix build/cache errors (see README troubleshooting).

## 4. Hardware quick reference

Full details, including the RGB data pin map and panel timing, are in `docs/HARDWARE.md`.

| Function | GPIO | Notes |
| --- | --- | --- |
| Display RGB: DE / VSYNC / HSYNC / PCLK | 18 / 17 / 16 / 21 | 480×480 RGB565 |
| Backlight | 38 | Active HIGH; HIGH before `gfx->begin()` |
| Display SWSPI: CS / SCK / MOSI | 39 / 48 / 47 | Init only, via `Arduino_SWSPI` |
| Touch GT911: SDA / SCL | 19 / 45 | `Wire1`, 100 kHz, 0x5D or 0x14 |
| SD card: CS / MOSI / MISO / SCK | 42 / 47 / 41 / 48 | FAT32; SPI 1 MHz; shares SCK/MOSI with display init |
| AS7343 sensor: SDA / SCL | 2 / 1 | `Wire`, I²C |
| OPI PSRAM: CS / CLK | 26 / 30 | Reserved by the core; **never reuse** |
| Native USB: D− / D+ | 19 / 20 | Keep CDC disabled; GPIO19 is touch SDA |

- Board flash/memory from esptool: ESP32-S3 (QFN56) rev v0.2, embedded 8 MB PSRAM, 16 MB flash.
- COM port in the lab: CH340 USB-serial on **COM4** (VID `1A86`, PID `7523`).

## 5. Build, flash and monitor

### Toolchain

- Arduino ESP32 core **3.3.12** (ESP-IDF v5.3-based), LVGL **v9.6.x** (latest source in
  `Documents/Arduino/libraries/lvgl` on the lab PC), `Arduino_GFX_Library`,
  `Adafruit AS7343`, `ArduinoJson`, BLE bundled with the ESP32 core.
- `lv_conf.h` in the sketch folder configures LVGL (see `docs/UI.md`).

### Exact FQBN

```text
esp32:esp32:esp32s3:UploadSpeed=921600,USBMode=default,CDCOnBoot=default,MSCOnBoot=default,DFUOnBoot=default,UploadMode=default,CPUFreq=240,FlashMode=qio,FlashSize=16M,PartitionScheme=default_8MB,DebugLevel=none,PSRAM=opi,LoopCore=1,EventsCore=1,EraseFlash=none,JTAGAdapter=default,ZigbeeMode=default
```

### CLI (generic)

Run from the sketch directory (`chemistry_test/`):

```bash
FQBN="esp32:esp32:esp32s3:UploadSpeed=921600,USBMode=default,CDCOnBoot=default,MSCOnBoot=default,DFUOnBoot=default,UploadMode=default,CPUFreq=240,FlashMode=qio,FlashSize=16M,PartitionScheme=default_8MB,DebugLevel=none,PSRAM=opi,LoopCore=1,EventsCore=1,EraseFlash=none,JTAGAdapter=default,ZigbeeMode=default"

# compile only
arduino-cli compile --fqbn "$FQBN" --build-path build .

# upload to the CH340 port (COM4 on the lab PC)
arduino-cli compile --upload -p COM4 --fqbn "$FQBN" --build-path build .
```

- On the lab PC, `arduino-cli.exe` is at
  `C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`.
- **CI compile gate:** `.github/workflows/compile-firmware.yml` runs the same
  `arduino-cli compile` (ESP32 core 3.3.12, LVGL v9.6.1, exact FQBN above) on
  GitHub runners when `chemistry_test.ino`/`lv_conf.h` change. Compile-only —
  upload/flash remains lab-PC/COM4 work, and a green CI run is **[VERIFIED]
  compiled**, never flashed evidence.
- A fresh `--build-path` recompiles LVGL and takes minutes. Reuse `build/` (outside the
  repo or ignored) to iterate quickly; **never run two compiles/uploads in parallel**.
- If you see `file truncated` / `in archive is not an object` linker errors, delete the
  stale Arduino build cache (see README → Troubleshooting) instead of editing library code.
- Close the Arduino IDE Serial Monitor before uploading. Flaky "port not selected" or
  `ECONNREFUSED 127.0.0.1:...` messages from the IDE are daemon disconnects, not upload
  failures — use `arduino-cli` to verify.

### Boot trace + verification

Capture UART0 at 115200 on COM4 after reset/upload. A healthy boot looks like:

```text
ESP-ROM:esp32s3-20210327
Build:Mar 27 2021
rst:0x1 (POWERON),boot:0x18 (SPI_FAST_FLASH_BOOT)
...
[BOOT] start
[DISP] backlight ON
[DISP] gfx->begin()
[DISP] gfx ready
[TOUCH] probing SDA=19 SCL=45
[TOUCH] GT911 ready at 0x5D
[BOOT] display init done
[SD] SPI.begin sck=48 miso=41 mosi=47 cs=42
[SD] SD.begin
[SD] SD.begin=1            # 1 with a FAT32 card inserted, 0 if no card detected
[BOOT] sdReady=1
[BOOT] blankSet=... blankRaw[8]=... sdReady=...
[CAL] boot creatinine calibrated=... stdDA=... stdAct=...
[CAL] boot co2 calibrated=... stdDA=... stdAct=...
[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: 0x39
[SENSOR] probe 0x39 on touch bus (SDA=19,SCL=45): err=2
[SENSOR] 0x39 ID(0x5A)=0x81 (AS7343 expects 0x81) CFG0=0x..
[SENSOR] AS7343 ready
[BOOT] sensor init done
[BOOT] UI built
[BOOT] WiFi AP up
[WiFi] AP: Belema Chemistry Analyzer IP: 192.168.4.1
[BOOT] WebServer up
[BOOT] BLE up - READY
=== Belema Chemistry Analyzer v6.0 Standalone (LVGL v9.6) ===
[SYSTEM] Ready
```

- `rst:0x8 (TG1WDT_SYS_RST)` repeated in a loop means `setup()` is hanging/crashing (often
  a pin conflict) — add `Serial0` checkpoints and move `initDisplay()` earlier.
- Touch presses print `[TOUCH] PRESS x=.. y=..` once per press transition.

## 6. Firmware map (`chemistry_test.ino`)

| Section | Contents |
| --- | --- |
| 1. PINS | All `#define` pin assignments and device names (`AP_SSID`, `BLE_NAME`, `AP_PASSWORD`). |
| 2. GLOBALS | Sensor, WebServer, BLE, display/LVGL, touch objects, buffers. |
| 3. ASSAYS | `AssayDef ASSAYS[28]`, calibration/QC structs (`AssayCal`, `QCEntry`, `QCTarget`, lookup tables). Assay parameters live here: wavelength, type (`endpoint`/`kinetic`), reference range, factors, standard concentration. |
| 4. SENSOR + MATH | `initSensor`, `readAllChannels` (one-shot library read), `WAVELENGTH_RAW_INDEX` (assay wavelength → AS7343 raw register index), `rawToAbsorbance`, `wavelengthToChannel`, `readAbsorbanceAt`, lookup interpolation, `calculateEndpoint`, `calculateKineticFactor`, `calculateKineticRatio`, `determineStatus`. |
| 5. KINETIC | `runKinetic` with special cases for `creatinine` (A30/A120) and `co2`; generic 2-point kinetic for other assays. |
| 6. STORAGE | `initSD`, `logResult`, `saveReport`, `saveCalibration`/`loadCalibration`, `saveQC`/`loadQC` (JSON/CSV on SD). |
| 7. WESTGARD | `evalWestgard` rules (1-2s, 1-3s, 2-2s, R-4s, 4-1s, 10x) using stored QC levels. |
| 8. TOUCH / DISPLAY | GT911 helpers + `readTouch`; `lvgl_flush`; `initDisplay` (ST7701S + RGB panel + LVGL display/indev). |
| 9. UI HELPERS | Theme palette (`COL_*`), `makeHeader`, `makeCard`, buttons/tiles, lists, textareas, keyboards, badge helper. |
| 10. ACTIONS | `performBlank`/`performStandardCalibration` (return bool; reject failed/unready sensor, failed reads/standards), `measureAssay` (blocks `NO SENSOR`, `NO BLANK`, `NO STANDARD`), `runQCCheck`. |
| 11. SCREEN REFRESH + BUILDERS | `refresh*` functions and `build*Screen` for home/assay/patient/panel/cal/QC/log/result/report. |
| 12. HTTP + BLE | `/status`, `/calculate`, `/setBlank`, `/assays`; `processBLECommand` + BLE setup. |
| 13. SETUP + LOOP | Boot sequence, LVGL tick, `server.handleClient()`, `lv_timer_handler()`. |

Data files on SD: `/calibration.json`, `/qc.json`, `/measurements.csv`, `/reports.csv`.

## 7. UI work quick rules

Full theme/helper/screen reference: `docs/UI.md`.

- Canvas is **480×480**. Use 14–16 px side margins, header 60 px, bottom back/primary
  buttons 48–52 px high, touch targets ≥ 44 px.
- Reuse the theme helpers/palette (`COL_*`, `makeHeader`, `makeCard`, `makeTile`,
  `makeBtnColored`, `makeBtn`, `makeGhostBtn`, `makeList`, `addListRow`, `styleTextarea`,
  `styleKeyboard`, etc.) rather than one-off styles. Screens must call `styleScreen()`.
- All screens are created once in `setup()` and kept in RAM; navigation is `showScreen(scr_*)`.
  Do not delete screens; clear/rebuild list rows via the `refresh*` functions.
- On-screen keyboards: `kb_patient` (text) and `kb_qc` (number); opened on textarea
  `LV_EVENT_CLICKED`, hidden by `READY`/`CANCEL`. Patient `READY` saves the ID and returns home.
- LVGL is v9 (`lv_obj_*`, `lv_display_*`, `lv_indev_*`, `lv_screen_load`, `lv_list_add_button`,
  `lv_obj_remove_flag`, flags live in `LV_STATE_*`, style keys in `LV_PART_*`).
- Memory: LVGL heap pool is **128 KB** (`LV_MEM_SIZE` in `lv_conf.h`). Compile-time static
  globals are ~204 KB (62% of DRAM), leaving ~123 KB for the runtime heap; many screens plus
  two keyboards are resident. Measure with `lv_mem_monitor()` before adding large widgets/
  images/fonts; prefer reuse or lower `LV_MEM_SIZE`/fonts if heap gets tight.
- Never rely on external font glyphs/symbols without checking the enabled Montserrat fonts
  (12/14/16/18/20/24/28/32 are enabled; 28 and 32 are large). Text is ASCII.

## 8. Verification checklist ("done" means)

1. `arduino-cli compile` succeeds; record flash/RAM figures in `docs/STATUS.md`.
2. Upload succeeds (`Hash of data verified`) and the board boots to `[BOOT] BLE up - READY`
   (no `TG1WDT_SYS_RST` loop, no crash).
3. On-device check of the changed behaviour (screen renders, touch coordinates respond,
   SD status, measurement) with evidence noted in `docs/STATUS.md`.
4. Update `docs/STATUS.md` (and `README.md`/`AGENTS.md`/`docs/*` if facts changed).
5. Commit (one focused change per commit) and push `main`. If push is rejected, fetch and
   rebase onto `origin/main` (remote docs/PRs may have advanced), then push.
6. If asked for a handoff zip, rebuild it from the committed tree with a top-level
   `chemistry_test/` folder and forward-slash paths.

## 9. Known pitfalls

- **Blank screen + watchdog loop after upload:** almost always a pin conflict/hang in setup
  (e.g. SD using GPIO26 = PSRAM CS) or missing LVGL tick. Check UART0 `Serial0` trace.
- **COM4 shows nothing after boot:** app logs may be on `Serial` (USB-OTG) if the board was
  built with CDC; always use `Serial0` for UART0 diagnostics and keep CDC disabled.
- **Touch dead / GT911 not found:** ensure USBMode/CDC default (GPIO19 free), SDA=19,
  SCL=45, 100 kHz, `Wire1`; scan 0x5D then 0x14.
- **`SD.begin=0`:** no card, non-FAT32 card, or bad contact. Pins must stay 42/47/41/48.
- **Kinetic waits**: creatinine 30 s + 90 s; CO₂ 60 s + 60 s; other kinetics 60 s.
  `runKinetic` shows the `scr_analysis` overlay (header "Analysis", elapsed-seconds
  countdown, scatter chart) while waiting; `waitForMs()` updates the countdown, calls
  `lv_refr_now(NULL)` and sleeps 50 ms per iteration. `lv_timer_handler()` is NOT
  usable there — it returns immediately when called from inside an LVGL event callback
  (`already_running` guard), which is why the overlay/chart previously never rendered.
  Sensor reads between waits still block briefly (~500 ms for AS7343 data), and the
  main `loop()` (HTTP client handling) is not serviced during a kinetic wait (the call
  is still inside the triggering handler/callback). Don't treat the UI as
  frozen/crashed.
- **`%f` prints as `f` in LVGL labels**: `lv_conf.h` has `LV_USE_FLOAT 0`, so LVGL's
  built-in printf ignores float conversions and outputs the literal `f` (result screen
  showed only "f"). Never pass `%f` to `lv_label_set_text_fmt`; use `String(v, 2)` or a
  `snprintf` buffer into `lv_label_set_text` (ESP32 `snprintf` supports floats).
- **AS7343 `readAllChannels()` order is SMUX register order, not wavelength order:**
  index 0 FZ 450, 1 FY 555, 2 FXL 600, 3 NIR 855, 4/5 VIS Clear, 6 F2 425, 7 F3 475,
  8 F4 515, 9 F6 640, 10/11 Clear, 12 F1 405, 13 F7 690, 14 F8 745, 15 F5 550, 16/17
  Clear. Always map assay wavelengths via `WAVELENGTH_RAW_INDEX[12]` (and keep
  `blankRaw[18]` in raw order). Indexing `raw[]` by `WAVELENGTHS[]` position made 515 nm
  read the broadband Clear channel — a cause of creatinine reading 0.00. Full map:
  `docs/HARDWARE.md`.
- **Creatinine/CO2 showing 0.00 / no reading:** first check the boot scan — the board
  currently finds no AS7343 on `Wire` (SDA=2, SCL=1): `scan: none`, `0x39` NACK on the
  touch bus, `[SENSOR] AS7343 begin failed`. Fix wiring/power (3V3, GND, SDA→GPIO2,
  SCL→GPIO1) or report the actual pins. With a detected sensor, ratio kinetics still
  return 0 unless `blankSet` is true and `cal[idx].calibrated && stdDeltaA > 0`. No SD
  card means calibration and blank are lost at reset, so run Blank → Standard (same
  assay) → Sample in one session after every power-up. Current firmware blocks with
  `NO SENSOR` / `NO BLANK` / `NO STANDARD` and shows `--` instead of 0.00; serial logs
  `[BLANK] raw:`, `[ABS] wl= raw[i]= blank= A= [SAT]`, `[CAL] boot ...`,
  `[KIN] ratio ...`. `[SAT]`/65535 means the channel saturated; all zeros in
  `[BLANK] raw:` means the sensor read failed.
- **COM4 busy on upload/capture:** `Could not open COM4 ... Access is denied` means
  Arduino IDE's Serial Monitor (or another terminal) holds the port. Close the Serial
  Monitor, then `arduino-cli compile --upload -p COM4 ...`.
- **Heap pressure:** `LV_MEM_SIZE 128K` leaves ~123 KB compile-time heap. If Wi-Fi/BLE
  allocation fails, lower the LVGL pool or object count (see `docs/UI.md`).
- **Build cache corruption:** clean `%LOCALAPPDATA%\arduino\sketches` cache and avoid
  parallel builds (README Troubleshooting).
- **Git remote moved:** remote `README.md` docs commits exist; always `git fetch` +
  `rebase origin/main` before pushing.

## 10. Backlog / where to start next

See the checklist in `docs/STATUS.md`. Immediate priorities:

1. Flash the current dark UI build, capture the COM4 boot trace, confirm rendering + no
   allocation failures, and do the visual/layout pass on the 480×480 panel.
2. Exercise Patient + QC keyboards, then run a full workflow (Blank → Standard → Sample →
   Result → Log, Panel → Report, QC Set/Run) and fix layout/touch issues.
3. Get SD detection working (`[SD] SD.begin=1`) and confirm calibration/QC/log persistence.
4. Recalibrate creatinine with a 177 µmol/L standard and verify the ratio end-to-end.
5. Future polish: heap monitoring, extra screen status cues.
