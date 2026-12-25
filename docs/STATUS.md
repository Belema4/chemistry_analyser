# Status — Belema Chemistry Analyzer firmware

_Last updated: 2026-12-25 (main, AS7343 detection owner-reported fixed — trace pending)_

Legend: **[VERIFIED]** = backed by compiler output, uploaded build, or captured serial
log. **[NOT FLASHED]** = compiled but not yet exercised on the device.
**[UNVERIFIED]** = assumed/not yet tested.

## Snapshot

| Area | State | Evidence |
| --- | --- | --- |
| Current source compiles | **[VERIFIED]** | `arduino-cli compile` (FQBN in `AGENTS.md`) after the AS7343 raw-index map, prerequisite/`sensorReady` guards and I2C scan: flash `1,727,999` bytes (51% of `3,342,336`); globals `204,528` bytes (62% of `327,680`), `123,152` bytes left for runtime heap/local variables. |
| Live kinetic analysis graph (`scr_analysis`) | **[VERIFIED (uploaded; visual pending)]** | `arduino-cli compile` (FQBN in `AGENTS.md`): kinetic waits run through `waitForMs()` (50 ms `delay()` loop, no blocking `delay()` for the whole wait); the `scr_analysis` overlay shows a header ("Analysis" / "Kinetic run in progress"), an elapsed-seconds countdown label and a scatter chart (X 0–120 s, Y 0–1000 in absorbance×100 units); points appended at each kinetic reading (creatinine 30/120 s, CO₂ 0/60/120 s, other kinetics 0 s/interval s). Each wait iteration, each point and both screen switches force a render with `lv_refr_now(NULL)` — `lv_timer_handler()` returns immediately when called from inside an LVGL event callback (its `already_running` guard), which is why the overlay never appeared before. Uploaded to COM4 at commit `c5e5e6d`; on-panel visual check pending. |
| Result value text | **[VERIFIED (uploaded; visual pending)]** | `lbl_result_value` is filled with `String(v, 2)` instead of `lv_label_set_text_fmt(..., "%.2f", v)`: LVGL's built-in printf has float support off (`LV_USE_FLOAT 0` in `lv_conf.h`), so `%f` printed a literal `f` on the result screen. Uploaded to COM4 at commit `c5e5e6d`; on-panel check pending. |
| Current firmware upload (this commit, 2026-12-25) | **[VERIFIED (uploaded & booted; visual pending)]** | `arduino-cli compile --upload -p COM4` (FQBN in `AGENTS.md`): all image hashes verified, `Hard resetting via RTS pin...`; flash `1,727,999` B (51%), globals `204,528` B (62%). Includes the AS7343 raw-register map, `NO SENSOR` / `NO BLANK` / `NO STANDARD` guards, failed-Standard rejection, boot I2C scan, `[BLANK]`/`[ABS]`/`[KIN]`/`[CAL]`/`[SENSOR]` diagnostics and home `Sensor:` status. Boot trace captured (below); on-panel visual pass pending. |
| Creatinine 0.00 diagnosis + fix | **[VERIFIED (code/library analysis, uploaded, booted); device sensor not detected]** | Causes of Result 0.00: (0) **sensor absent on I2C** — logged boot shows `[SENSOR] ... scan: none` / `[SENSOR] AS7343 begin failed` / `[BOOT] sensor init FAILED`, so no real reading can be produced at all (see next row). (1) **wrong photodiode** — 515 nm was read from `raw[4]` (VIS_TL_0 Clear) because `WAVELENGTHS[12]` was treated as sorted; the Adafruit library returns raw registers in auto-SMUX order (515 nm = `raw[8]` F4). Fixed with `WAVELENGTH_RAW_INDEX[12]` mapping (`docs/HARDWARE.md`). (2) **no valid calibration** — `calculateKineticRatio()` returns 0 unless `cal[idx].calibrated && stdDeltaA > 0`; creatinine/CO2 need a Standard run (same session if no SD card persists it; `ASSAYS[]` has `stdDeltaA = 0`). (3) **no blank** — `!blankSet` makes `rawToAbsorbance()` return 0 for every read. Fix: Sample/QC are now blocked with `NO SENSOR` / `NO BLANK` / `NO STANDARD` (Result screen shows `--` + instruction, badge red, nothing logged) instead of 0.00; Standard is rejected and not saved if blank is missing, endpoint abs ≤ 0, or kinetic ΔA ≤ 0 (a failed repeat no longer overwrites calibration); Blank fails if the sensor is not ready or all 18 raw values are 0. Serial diagnostics added: `[BLANK] raw: 18 values`, `[ABS] wl= raw[i]= blank= A= [SAT]`, `[KIN] ratio ...`, `[CAL] boot creatinine|co2 ...`, `[SENSOR]` init/read failures. |
| AS7343 sensor I2C detection | **[VERIFIED: SENSOR NOT DETECTED]** | Boot trace of the uploaded build: `[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: none`, `[SENSOR] probe 0x39 on touch bus (SDA=19,SCL=45): err=2`, `[SENSOR] AS7343 begin failed`, `[BOOT] sensor init FAILED`. No I2C device ACKs on GPIO2/1, and 0x39 does not answer on the touch bus either. Earlier firmware ignored `initSensor()`'s false return and still printed `[BOOT] sensor init done`, masking the failure. Check AS7343 power (VIN→3V3, GND), SDA→GPIO2, SCL→GPIO1 and connector seating; if the sensor is wired to other GPIOs, update `SENSOR_SDA_PIN`/`SENSOR_SCL_PIN` (currently 2/1). |
| AS7343 sensor I2C detection (fix) | **[UNVERIFIED — owner-reported]** | Owner reports 2026-12-25: sensor now detected on Serial Monitor (wiring/power issue resolved on the bench). ACTION: paste the boot `[SENSOR]`/`[BOOT]` lines to upgrade this to VERIFIED, then proceed — S6-0 gate passed → S6-1 verify the `WAVELENGTH_RAW_INDEX` map using `[ABS]` diagnostics → Sweep 5 assays (creatinine 177 end-to-end still needs Blank + Standard in-session). |
| Live graph toggle + endpoint graph (mainline `chemistry_test.ino`) | **[VERIFIED — compiled]** | Calibration screen gained a persisted "Live graph" switch (Preferences `ui`, default ON; Home status line shows `Graph: ON/OFF`). Screen endpoint tests now run a labelled 10 s graph window (10 samples 1 s apart, median absorbance) like kinetics; the analysis screen is labelled with assay + wavelength + mode, axis captions (`Abs x100` / `Time (s)`), a live `A = … @ … s` readout, and a fresh trace per test (series recreated in `analysisShow`). Kinetic overlay honours the toggle; API/BLE/QC/Panel paths unchanged. `candidates/chemistry_test_v7/` untouched. Compiled green in CI 2026-12-25 (run 51798461412; ESP32 core 3.3.12, LVGL v9.6.1, lab FQBN via `.github/workflows/compile-firmware.yml`): sketch 1,730,627 B (51%), globals 204,552 B (62%). CI caught one real error in the new code (`lv_event_get_target` void* cast), fixed same day. Still **not uploaded/flashed** — lab-PC upload and bench behaviour checks remain outstanding (Sweep 1). |
| v7 candidate (`candidates/chemistry_test_v7/chemistry_test_v7.ino`) | **[VERIFIED: DOES NOT COMPILE]** | Moved out of the sketch root into its own sketch folder (a sibling `.ino` is concatenated into `chemistry_test.ino` by Arduino and produces redefinition errors on every symbol). Standalone compile on 2026-12-25 fails: missing `WestgardResult`, `maxst_add_btn`/`buf`/`e`/`item` undeclared in `refreshQCList()`, `timingRefreshFields()` undeclared, `lv_obj_get_user_data` given the event object instead of `lv_event_get_target(e)`, left over pre-v9 API (`lv_scr_load`, `Arduino_ST7701_RGBPanel`, old `Arduino_ESP32RGBPanel` constructor arity, `fillScreen(BLACK)`), plus old SD pins 33/25/26/27 (GPIO26 = PSRAM CS) and old "Chemistry Analyzer" branding. Not flashable; base is the pre-redesign firmware. |
| Live kinetic analysis graph build upload | **[VERIFIED (uploaded; visual pending)]** | `arduino-cli compile --upload -p COM4` (FQBN in `AGENTS.md`): all image writes ended with `Hash of data verified.` and `Hard resetting via RTS pin...`; flash `1,724,459` B (51%), globals `204,528` B (62%). Boot trace and on-panel visual pass pending. |
| Display + touch bring-up | **[VERIFIED]** | Pre-redesign build (`chem_build10`) uploaded to COM4, booted past `[DISP] gfx ready` and `[TOUCH] GT911 ready at 0x5D`; touch presses printed `[TOUCH] PRESS x=.. y=..`. |
| Device branding | **[VERIFIED]** | AP SSID / BLE name / boot banner now read `Belema Chemistry Analyzer`. |
| SD pin remap | **[VERIFIED (no card)]** | `[SD] SPI.begin sck=48 miso=41 mosi=47 cs=42`, `[SD] SD.begin=0` — no card/failure at last boot; GPIO26 removed. Needs a real FAT32 card to confirm `SD.begin=1`. |
| Dark LVGL UI redesign (`2cd1708`) | **[VERIFIED (uploaded; visual pending)]** | Uploaded to COM4 (hash verified); not yet viewed on the 480×480 panel. |
| On-screen keyboards (`kb_patient`, `kb_qc`) | **[NOT FLASHED]** | Present in source, compile clean; not tapped on device. |
| Creatinine 177 standard end-to-end | **[UNVERIFIED]** | Code uses `(A120 - A30)test / (A120 - A30)std * 177` with `stdActivity = 177.0`; `stdDeltaA` comes from a creatinine Standard run with ΔA > 0 (`ASSAYS[]` default is 0, not 0.010). Needs a detected AS7343 (currently none on I2C), Blank + Standard (same session unless SD persists calibration) and S6-1 bench confirmation of raw[8]=F4 515 nm. Current firmware blocks with `NO SENSOR`/`NO BLANK`/`NO STANDARD` + `--` instead of 0.00, and nothing is logged for blocked runs. |

## What changed in the last handoff (`2cd1708`)

- Sketch renamed `chemistry_analyser.ino` → `chemistry_test.ino` (folder/sketch name match).
- Rebranded title, AP SSID, BLE name, boot banner.
- SD moved from GPIO33/25/26/27 to onboard slot CS=42, MOSI=47, MISO=41, SCK=48
  (GPIO26 was conflicting with OPI PSRAM CS). SD init runs after display init at 1 MHz.
- GT911 touch fixed: `Wire1`, SDA=19, SCL=45, point parsing little-endian per axis, 0–479
  bounds check, press-transition-only debug log.
- LVGL v9.6 upgrade with `lv_tick_inc()` in `loop()`.
- Dark theme + shared UI helpers; all screens rebuilt with cards, pills, tiles, lists,
  and textareas; dark soft keyboard on Patient (text) and QC (number) screens.
- `lv_conf.h`: dark default theme, Montserrat 12/14/16/18/20/24/28/32 enabled,
  `LV_MEM_SIZE = 128 KB`, `LV_USE_KEYBOARD = 1`.

## Known issues / risks

1. **UI not yet visually verified** on the panel (the redesign build was uploaded; hash verified) — spacing, clipping, contrast, keyboard
   overlap and touch targets need a first-flash layout pass.
2. **Runtime heap is tight**: ~123 KB free after static globals; Wi-Fi AP + BLE +
   LVGL allocator all come from it. If allocation fails or the board resets when opening
   screens, reduce `LV_MEM_SIZE` to 96 KB or trim resident screens/objects. Measure with
   `lv_mem_monitor()`.
3. **Kinetic waits are still blocking inside the event callback**: creatinine 30 s + 90 s,
   CO₂ 60 s + 60 s, other kinetics 60 s. `runKinetic` shows the `scr_analysis` overlay
   (header "Analysis" / "Kinetic run in progress", elapsed-seconds countdown label,
   scatter chart) while waiting; `waitForMs()` updates the countdown, forces a render with
   `lv_refr_now(NULL)` and sleeps 50 ms per iteration. Do **not** rely on
   `lv_timer_handler()` there: LVGL's timer handler refuses concurrent/re-entrant calls
   (`already_running` guard) and returns immediately when invoked from an event callback,
   so timers, animations, touch polling and the chart's refresh timer never run during the
   wait — only the explicit `lv_refr_now()` draws the overlay and new points. Sensor
   reads between waits still block briefly (up to ~500 ms for AS7343 data), and the main
   `loop()` (HTTP client handling) is not serviced during a kinetic wait. Don't treat the
   UI as frozen/crashed. Preconditions (`NO BLANK` / `NO STANDARD`) are checked before
   `runKinetic`, so blocked runs return immediately without the 30/120 s wait.
4. **Never pass `%f` to `lv_label_set_text_fmt` / LVGL label formatting**: the sketch's
   `lv_conf.h` has `LV_USE_FLOAT 0`, so LVGL's built-in printf prints a literal `f` for
   `%f` (the result screen showed only "f"). Format floats with `String(v, 2)` or a
   `snprintf` buffer and call `lv_label_set_text` (the ESP32 `snprintf` handles floats).
   The same applies to `lv_chart_set_value_string`-style callbacks.
5. **AS7343 not detected on I2C (current blocker):** boot scan on `Wire` (SDA=2,
   SCL=1) reports `scan: none`; probing 0x39 on the touch bus returns `err=2` (NACK);
   `as7343.begin()` fails and `sensorReady` stays false. Earlier firmware ignored
   `initSensor()`'s return and still printed `[BOOT] sensor init done`, masking it.
   With no sensor every reading was zero: Sample now blocks with `NO SENSOR` and `--`
   instead of 0.00, and Blank fails with "sensor not detected". Check AS7343 power
   (VIN→3V3, GND), SDA→GPIO2, SCL→GPIO1 and connector seating; if the sensor is wired
   to other GPIOs, change `SENSOR_SDA_PIN`/`SENSOR_SCL_PIN` (currently 2/1) and update
   `docs/HARDWARE.md`. The boot scan lists every ACK address found on `Wire`.
6. **SD card not yet detected** in boot trace (`SD.begin=0`). Check card is FAT32, seated,
   and wiring on 42/47/41/48. Without SD, calibration/QC/logs/reports do not persist, so
   a power cycle clears Blank and all Standards and must be followed by Blank → Standard
   (creatinine/CO2) in the same session. The home status line shows `SD: NO`.
7. **Mode-specific deadlocks to avoid**: native USB CDC (`USBMode=hwcdc`/`CDCOnBoot=cdc`)
   claims GPIO19 (touch SDA). Keep `USBMode=default,CDCOnBoot=default`.
8. **`Serial` is USB-OTG** and invisible on COM4; all boot diagnostics must use `Serial0`.
9. **Assay table sanity**: `tbili`/`dbili` carry placeholder fields (`stdAbs`/`stdConc` =
   0, hardcoded factors 185/246 used); `co2_end` has `stdAbs=0`; verify assay table
   values against reagents before trusting results.
10. **Creatinine/CO2 need a Standard run after Blank**: the ratio methods return 0 (and
    the pre-fix UI showed 0.00) when `blankSet` is false or no valid Standard calibration
    (`calibrated && stdDeltaA > 0`) exists. With no SD card, repeat Blank → Standard
    after each power-up. The current build reports `NO SENSOR` first when the sensor is
    missing, then `NO BLANK` / `NO STANDARD`; nothing is logged for blocked runs.
11. **Never index AS7343 `raw[]` by wavelength-table position**: `readAllChannels()`
    returns SMUX register order; use `WAVELENGTH_RAW_INDEX[]`. 515 nm is `raw[8]` (F4),
    not `raw[4]` (VIS_TL_0 Clear). `blankRaw[18]` is stored in raw-register order.
12. **COM4 busy on upload**: esptool `Could not open COM4 ... Access is denied` means
    another process (usually Arduino IDE Serial Monitor) holds the port; close the
    monitor, then re-run `arduino-cli compile --upload -p COM4`. The same lock blocks
    opening a capture port until the monitor is closed.

## Next steps (in order)

1. Fix the AS7343 connection/power: the current boot scan finds no I2C devices on
   SDA=2/SCL=1 (`[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: none`), so the sensor cannot
   produce any reading yet. Verify 3V3/GND and SDA→GPIO2, SCL→GPIO1 (or report/change
   the actual pins). A good boot must log `scan: 0x39`, `[SENSOR] 0x39 ID(0x5A)=0x81
   (AS7343 expects 0x81)` and `[SENSOR] AS7343 ready` / `[BOOT] sensor init done`.
2. Once the sensor is detected, exercise the workflow with a serial capture: Home →
   Sample before Blank/Standard must show `NO BLANK` or `NO STANDARD` with `--` (no
   120 s run, no log row). Then Blank (capture `[BLANK] raw:` values; check `raw[8]`
   fits 1..65534), select Creatinine, Standard with the 177 µmol/L standard
   (`[ABS] wl=515 raw[8]=...`, `[CAL] creatinine kinetic stdDeltaA=...`), then Sample
   (`[KIN] ratio ... -> value`). `[SAT]`/65535 means the channel saturated.
3. Confirm `[BOOT] BLE up - READY` in the captured boot trace and no
   `TG1WDT_SYS_RST` loop.
4. Visual pass on every screen at 480×480: Home, Select Assay, Patient (+ keyboard),
   Calibration, QC (+ number keyboard), Log, Result (numeric value, NO BLANK/NO
   STANDARD blocked states), Panel Builder, Panel Report. Also re-check the kinetic
   analysis overlay/countdown/chart during the Standard/Sample runs.
5. Interaction pass: tile navigation, patient save/cancel, QC set targets + run level
   (+ blocked QC pill when no blank/standard), panel add/remove + run panel.
6. Insert FAT32 card; verify `[SD] SD.begin=1` and persistence of `/calibration.json`,
   `/qc.json`, `/measurements.csv`, `/reports.csv` across reboot.
7. Recalibrate creatinine with 177 µmol/L standard; measure and compare (Sweep 6 S6-1
   confirms the channel map on hardware before trusting numbers).
8. Monitor heap (`lv_mem_monitor()`, `ESP.getFreeHeap()`) with Wi-Fi + BLE connected.
9. Backlog: Levey-Jennings chart; status indicator for SD/touch/calibration on screen.

## Verification log

| Date | Action | Result |
| --- | --- | --- |
| 2026-12-25 | Upload final build (I2C scan + `sensorReady`/`NO SENSOR` guard, flash `1,727,999` B) via `arduino-cli compile --upload -p COM4` | `Hash of data verified.`, `Hard resetting via RTS pin...`. Boot capture: `[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: none`; `[SENSOR] probe 0x39 on touch bus (SDA=19,SCL=45): err=2`; `[SENSOR] AS7343 begin failed`; `[BOOT] sensor init FAILED`; otherwise UI/WiFi/BLE up. **AS7343 not detected on I2C** — wiring/power to check. |
| 2026-12-25 | Upload creatinine 0.00 fix build (flash `1,727,135` B, commit `10ca94d`) after Serial Monitor closed | All image hashes verified; boot capture shows new `[SENSOR] AS7343 begin failed` / `[BOOT] sensor init FAILED` (earlier build had printed `sensor init done` without checking), `SD.begin=0`, blankSet=0, cal=0. No 0.00 can be produced now: guarded. |
| 2026-12-25 | Upload attempt of the creatinine 0.00 fix build (`chemistry_test.ino`, flash `1,727,135` B) via `arduino-cli compile --upload -p COM4` | **FAILED**: esptool `Could not open COM4, the port is busy or doesn't exist` / `PermissionError(13, 'Access is denied.')`. Arduino IDE (PID 10436) held COM4 (Serial Monitor). Uploaded later after the monitor was closed (row above). |
| 2026-12-25 | `arduino-cli compile` after AS7343 raw-register index map (`WAVELENGTH_RAW_INDEX[12]`), one-shot `readAllChannels()` via the library, prerequisite guards (`NO BLANK` / `NO STANDARD`), failed-Standard rejection, and `[BLANK]`/`[ABS]`/`[KIN]`/`[CAL]`/`[SENSOR]` `Serial0` diagnostics | Pass: flash `1,727,135` B (51%), globals `204,528` B (62%), RAM `123,152` B left. Uploaded as `10ca94d`. Code-level diagnosis of creatinine 0.00: wrong raw channel for 515 nm + uncalibrated ratio returns 0 + no blank returns 0; boot later added the primary finding that the sensor itself is not detected. |
| 2026-12-25 | Upload `c5e5e6d` (latest `origin/main`, `chemistry_test.ino`, LVGL 9.6) via `arduino-cli compile --upload -p COM4 ... --build-path ...` | `Hash of data verified.` for bootloader, partitions, boot_app0 and app; `Hard resetting via RTS pin...`; flash 1,724,575 B (51%), globals 204,528 B (62%). Upload complete; boot trace / on-panel verification pending (capture `[BOOT]` and a Creatinine run with the analysis overlay + result screen). |
| 2026-12-25 | `arduino-cli compile` of `chemistry_test.ino` after moving the v7 candidate to `candidates/chemistry_test_v7/` (sketch root back to one `.ino`) | Pass: flash 1,724,575 B (51%), globals 204,528 B (62%), RAM 123,152 B left. Before the move the same compile failed with redefinition of every symbol (v7 `.ino` concatenated into the sketch). |
| 2026-12-25 | Standalone compile of `chemistry_test_v7.ino` (temp sketch folder with `lv_conf.h` copy, LVGL 9.6.1) | **FAIL** (first compile attempt of the v7 candidate): `WestgardResult` does not name a type; undeclared `maxst_add_btn`/`buf`/`e`/`item` in `refreshQCList`; `timingRefreshFields()` undeclared; `lv_obj_get_user_data(lv_event_get_target(e))` passes `void*`; `lv_scr_load`/`Arduino_ST7701_RGBPanel`/38-arg `Arduino_ESP32RGBPanel`/`BLACK` not available on the installed GFX/LVGL versions. Candidate is not buildable. |
| 2026-12-25 | `arduino-cli compile` with overlay render fix (`lv_refr_now(NULL)` in `waitForMs()`, `addAnalysisPoint()`, `analysisShow()`, `analysisRestore()`) and `String(v, 2)` result formatting (replacing `%.2f` in `lv_label_set_text_fmt`) | Pass: flash 1,724,575 B (51%), globals 204,528 B (62%), RAM 123,152 B left. **[NOT FLASHED]** — fixes the "overlay never appears" and result "f" symptoms in code; on-panel confirmation pending. |
| 2026-12-25 | `arduino-cli compile` with live kinetic analysis graph (scr_analysis overlay: countdown + scatter chart, LVGL-pumping `waitForMs()` waits) | Pass: flash 1,724,459 B (51%), globals 204,528 B (62%), RAM 123,152 B left. |
| 2026-12-25 | Upload current build (commit `7627ae9`) via `arduino-cli compile --upload -p COM4 ... --build-path ...` | `Hash of data verified.` for all image writes; `Hard resetting via RTS pin...`; flash 1,724,459 B (51%), globals 204,528 B (62%). Upload completed; boot trace capture not possible in this session (serial tooling unavailable). |
| 2026-12-24 | `arduino-cli compile` FQBN (see `AGENTS.md`), `chemistry_test/` at `2cd1708` | Pass: flash 1,722,667 B (51%), globals 204,504 B (62%). |
| earlier | Upload `chem_build10` (pre-redesign), monitor COM4 | Booted to `[BOOT] BLE up - READY`; `SD.begin=0`; GT911 at 0x5D; touch presses logged. |
| earlier | Touch + SD pin fixes flashed | Touch working; SD pins 42/47/41/48 initialized after display; no watchdog loop. |
| 2026-12-24 | Upload current UI build (commit `2cd1708`) via `arduino-cli compile --upload -p COM4 ... --build-path ...` | `Hash of data verified.`; `Hard resetting via RTS pin...`; flash 1,722,667 B (51%), globals 204,504 B (62%). Upload completed; boot trace capture not possible in this session (serial tooling unavailable). |
| 2026-12-24 | Sweep 0 repo hygiene (see `docs/SWEEP.md`) | **[VERIFIED]** repo synced clean to `1cad5e7` on `main`; superseded PR #2 closed (not merged — its `lv_conf.h` trim would disable the keyboard widget); sweep plan + S0-3 FQBN→IDE tick-list added. **[UNVERIFIED]** lab-PC sync (S0-1) and IDE Tools confirmation (S0-3) — owner evidence pending. Next: Sweep 1 boot trace. |
| 2026-12-24 | Sweep 1 runbook prepared (`docs/SWEEP.md` §Sweep 1) | **[UNVERIFIED]** exact `arduino-cli` compile/upload block (AGENTS FQBN, COM4) and Serial0 pass checklist written; corrected end-of-trace to `[BOOT] BLE up - READY` (banner/`[SYSTEM] Ready` are on USB-OTG `Serial`, invisible on COM4). Awaiting lab compile tail + upload hash + full boot log. |
| 2026-12-24 | Device-deferred items consolidated; Sweep 2 prepared | **[UNVERIFIED]** all lab-PC/device-only work (S0 lab items, S1 compile/upload/trace, S2 photos, S3–S9 bench tasks, RTC/suction hardware) listed in `docs/DEVICE-TODO.md` for later execution on the ESP32; planning continues cloud-side meanwhile. Sweep 2 per-screen photo checklist + defect-ID protocol added to `docs/SWEEP.md` — **[NOT RUN]**, no screen claimed verified. |
| 2026-12-24 | Sweep 3 interaction script prepared | **[NOT RUN]** nine-point touch-coordinate sweep, navigation matrix, patient/QC keyboard step scripts (incl. code-predicted behaviours to confirm: patient CANCEL stays without reverting text; QC CANCEL keeps typed text; empty QC Set saves 0.0/0.0 with a “saved” pill) written into `docs/SWEEP.md` §Sweep 3 and tracked as `DEVICE-TODO.md` D-S3. No touch/keyboard behaviour claimed verified. |
| 2026-12-24 | Sweep 4 SD/persistence script prepared | **[NOT RUN]** six ordered write triggers with expected file contents, reboot-persistence table (incl. RAM-only panel/report history), no-card behaviour, and probes (silent no-card saves, corrupt-JSON recovery, >2 KB log seek, comma-in-patient-ID CSV break) written into `docs/SWEEP.md` §Sweep 4 and tracked as `DEVICE-TODO.md` D-S4. No SD persistence claimed verified; earlier `SD.begin=0` state stands. |
| 2026-12-24 | Sweep 5 workflow smoke script prepared | **[NOT RUN]** sessionised bench script (A: Urea endpoint incl. pre-standard probe, AST 60 s kinetic, Creatinine 30 s/120 s ratio vs 177; B: CO2 reversed-sign ratio, endpoint-only Panel, Sodium QC no-target/Westgard-rule probes; C+: 28-assay matrix with per-assay code-path notes) written into `docs/SWEEP.md` §Sweep 5, tracked as `DEVICE-TODO.md` D-S5. Code-predicted behaviours flagged for confirmation (pre-calibration endpoint defaults, code 3-1s vs documented 4-1s, no-target QC = OK). No assay result claimed verified. |
| 2026-12-24 | Sweep 6 sensor bench script prepared | **[NOT RUN]** code/library analysis predicts the firmware `WAVELENGTHS[12]` table (sorted assumption) mismatches the AS7343 18CH auto-SMUX readout order (FZ/FY/FXL/NIR/Clear×2/F2/F3/F4/F6/…), i.e. every assay may read a different physical photodiode than named (true 405/550/690/745 at unreachable indices 12–15). Bench script (12-setting channel map per coloured standard, dilution linearity, 10× repeatability, 15-min drift) written into `docs/SWEEP.md` §Sweep 6, tracked as `DEVICE-TODO.md` D-S6; defects `R-01…R-07`, fix deferred to Epic A. No channel mapping claimed verified either way pending bench evidence. Follow-up 2026-12-25: firmware now maps `WAVELENGTHS[]` → raw registers via `WAVELENGTH_RAW_INDEX[12]` (515 nm → `raw[8]` F4) and the library's one-shot `readAllChannels()` is used directly; compile-verified only, S6-1 bench confirmation still pending. |
| 2026-12-24 | Sweep 7 heap/stability script prepared | **[NOT RUN]** verified by grep that the sketch has zero heap/watchdog instrumentation today. `docs/SWEEP.md` §Sweep 7 now specs the S7-0 logging patch verbatim (LVGL mem monitor on, RTC-NOINIT boot counter surviving watchdog resets, 10 s `[HEAP]` Serial0 line reusing loop()'s tick variable — own commit when the bench session starts) plus baseline-state captures, 15-min UI-cycling soak, assay-run soak watching the 30–120 s kinetic waits for resets, API load, and 60-min idle endurance; tracked as `DEVICE-TODO.md` D-S7, defects `H-01…H-05`. No stability claim made. |
| 2026-12-24 | Sweep 8 API compatibility script prepared | **[NOT RUN]** code-verified contract: four HTTP handlers all-200 with no auth and no error signalling (pre-blank `/calculate` = 200 + `0.000000`; Python consumers must check `blank_set`); BLE set is larger with reduced shapes (no `blank_set`, `{key,name}`-only assays in one notify → MTU truncation risk) plus `PATIENT` (unbounded vs the 256 B `/status` doc), `ASSAY`, `MEASURE`, `RUN_PANEL`, `QC_L1…3`. Full HTTP+BLE capture script with edge/negative probes written into `docs/SWEEP.md` §Sweep 8, tracked as `DEVICE-TODO.md` D-S8; payload risks `A-01…A-05` to be hunted on device. No API compliance claimed; AP password still hardcoded `analyzer123` (Epic B). |
| 2026-12-24 | Sweep 9 calibration/QC integrity script prepared | **[NOT RUN]** code audit vs HANDOFF §6c: auto-store + repeat-replace implemented; failed-standard guard absent — unconditional save overwrites prior calibration (F1 no-blank demo: `stdAbs=0.0` + `calibrated:true` stored, silently masked by table-default fallback in `calculateEndpoint`); no date fields in calibration/QC schemas and no RTC, so expiry is unenforceable; no wavelength editing/approval anywhere (nominal assay distances ≤10 nm, but 35–380 nm/Clear if Sweep 6 confirms `R-01`); AST/ALT colorimetric run on built-in tables pending owner provenance verdict; Wi-Fi password changeable+stored unimplemented. Reversible demo script (backup S9-0 → restore/verify S9-9) written into `docs/SWEEP.md` §Sweep 9, tracked as `DEVICE-TODO.md` D-S9; defects `K-01…K-07` queued for Epic B. No integrity rule claimed verified. (Also fixed the stale Sweep 4 tracker row to ◐.) Follow-up 2026-12-25: Standard saves now reject no-blank / abs ≤ 0 / ΔA ≤ 0 without overwriting (code compiled, not flashed), Blank rejects all-zero reads, and uncalibrated ratio kinetics report `NO STANDARD` instead of 0.00; dates, wavelength approval and Wi-Fi password storage remain open. |
| 2026-12-25 | v7.0 candidate: editable kinetic timing window | **[NOT COMPILED]** per-assay read times (t1/t2 seconds, defaults creatinine 30/120, CO2 0/120, other kinetics 0/interval) editable on-device via Calibration → Timing and persisted in Preferences `timing` keyed by assay name; both kinetic paths (tick engine, API/BLE `measureAssay` + standard calibration) now use kinT1/kinT2 with factor interval = t2−t1, fixing the CO2 tick-deadline ΔA≈0 flaw and the fixed 30 s+90 s API timing. Timing screen carries its own LVGL keyboard (v7.0 has none elsewhere — Patient/QC textareas remain keyboardless, for Sweep 3). `chemistry_test.ino` unchanged. Awaiting Sweep 1 compile/upload on lab PC; no timing behaviour claimed verified. |
