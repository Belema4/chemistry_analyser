# BELEMA Chemistry Analyzer: Handoff

Status (chemistry_test_v3.zip): NOT compiled or flashed.
Device 2026-12-25: `chemistry_test.ino` at HEAD (LVGL 9.6) is the build on COM4 (all image
hashes verified, hard reset via RTS; flash 1,727,999 B, globals 204,528 B); boot trace captured,
on-panel check pending. Includes the overlay render fix (`lv_refr_now`), `String(v, 2)` result
text, AS7343 raw-register map (`WAVELENGTH_RAW_INDEX`, 515 nm → `raw[8]` F4), one-shot
`readAllChannels()`, prerequisite guards (`NO SENSOR` / `NO BLANK` / `NO STANDARD` instead of
0.00; failed Standard/Blank rejected and not saved), boot I2C scan and `[BLANK]`/`[ABS]`/`[KIN]`/
`[CAL]`/`[SENSOR]` Serial0 diagnostics.
**Current blocker:** the boot scan finds no I2C device on SDA=2/SCL=1
(`[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: none`), 0x39 NACKs on the touch bus too, and
`as7343.begin()` fails (`[BOOT] sensor init FAILED`). The sensor therefore returns no readings
at all; no assay can give a real result until the AS7343 wiring/power is fixed (3V3, GND,
SDA→GPIO2, SCL→GPIO1, or report the actual pins). Earlier firmware ignored `initSensor()`'s
false return and still printed `sensor init done`, hiding this. `docs/STATUS.md` has the full
diagnosis and next steps. **Update 2026-12-25:** owner reports the sensor is now detected on the
Serial Monitor (wiring/power issue resolved); pasted boot trace pending — see `docs/STATUS.md`.
The v7 candidate does not compile and was moved to `candidates/chemistry_test_v7/` (see `docs/STATUS.md`).
v3 adds: patient age, sex, diagnosis and sample type (saved in *_v2.csv files); graph and countdown for
endpoint tests (10 s read window) as well as kinetic; graph kept on each result until Next/Done.
Graphs are not saved for later review.
Done: live kinetic graph, MANUAL/AUTO wavelength with 15 nm approval, three-point CO2 with replicates,
app-compatible /setBlank and /calculate.
Not done: CO2 timed blank correction, manual time/absorbance points, calibration curve, Levey-Jennings and
trend graphs, serum blanks, unit conversion, derived tests, remaining assays, AST/ALT table entry,
Wi-Fi password setting, clock, suction. Approvals are stored without a date until the clock is added.

Candidate firmware: `candidates/chemistry_test_v7/chemistry_test_v7.ino` (v7.0, LVGL v9.6) is kept in its own
sketch folder (not compiled with `chemistry_test.ino`; a sibling `.ino` in the sketch root breaks the
build) for compile/bench evaluation; the device still runs the original firmware (see status above).

Owner revision (25 Dec 2026, v6.zip lineage): sections 6f/6g below record the v4–v6 zip changes
(chart recreated per test, patient name, *_v3.csv logs, no-signal rejection with blank/sample counts,
v5/v6 result-display changes, open 0.0-results/lamp item). That zip lineage is not in this repo; the
device status above (`chemistry_test.ino`, flashed) is the current repo firmware.

## 1. Sources
| Source | Role |
|---|---|
| `BELEMA_Chemistry_Analyzer_v8_6_...py` (KivyMD, about 9,440 lines) | Statement of intent |
| `chemistry_test.ino` (ESP32-4848S040C, LVGL v9) | Original firmware |
| `chemistry_test_upgraded.zip` | First pass: safety, non-blocking and navigation changes. Superseded |
| `chemistry_test_v2.zip` | Superseded |
| `chemistry_test_v3.zip` to `v5.zip` | Superseded |
| `chemistry_test_v6.zip` | Current firmware (zip lineage; not in this repo — see status above) |
| `candidates/chemistry_test_v7/chemistry_test_v7.ino` | Candidate firmware v7.0 (LVGL v9.6): tick-based kinetics, live chart/countdown, NaN guard, editable per-assay kinetic timing (Calibration → Timing window, Preferences 'timing'). Separate sketch folder (own `lv_conf.h` copy) so it does not collide with `chemistry_test.ino`; does not compile yet (see `docs/STATUS.md`) |

Review depth: assay definitions, main calculations, device protocol, creatinine timing and parts of QC were read.
Reports, validation studies, most UI code and `emr_bridge` (not supplied) were not.

## 2. Intent
A low-cost clinical chemistry analyzer: ESP32 photometer plus software for patient entry, blank, calibration,
endpoint and kinetic assays, derived results, QC, reports, audit trail, method validation and EMR link.

## 3. Proposed architecture (to confirm)
The touchscreen device runs routine testing on its own. The Python app stays as the workstation for reports,
validation and EMR, using the device as its sensor.

Firmware layers, each depending only on those below it:
1. UI (LVGL) and remote API (HTTP, BLE)
2. Job engine: non-blocking state machine for prompts, timing, cancel
3. Calculations: pure functions, testable on a PC
4. Assay registry: one data table (key, wavelength, method, timing, unit, range)
5. Calibration, QC and log storage (versioned files)
6. Sensor, clock and pump drivers

Suggested layout: `chemistry_test.ino` plus `src/{sensor,assays,calc,jobs,storage,api,ui}`.

## 4. Device API the app expects
- `GET /status`
- `GET /setBlank`: HTTP 200 with a success/status field, blank captured at the time of the call
- `GET /calculate?wavelength=N`: HTTP 200 with `absorbance`

v2 captures the blank immediately and returns 200 with `success`.

## 5. Assay spec taken from the app
- Endpoint: Beer-Lambert against a standard; some use a serum blank.
- AST/ALT colorimetric: lookup tables, serum blank, dilution factor 10.
- Bilirubin: fixed factors (total 185, direct 246).
- HDL: standard ratio, or direct factor (Abs x 570, mg/dL).
- Creatinine: readings at 30 s and 120 s; dA = A120 - A30; result = dA test / dA std x std concentration.
- CO2 kinetic: timed standard, blank and sample; (dAs - dAb) / (dAstd - dAb) x std concentration.
- Other kinetics: factor or ratio method.
- Derived: LDL (Friedewald, De Cordova), cardiac risk, eGFR, anion gap, globulin, A/G, corrected calcium,
  indirect bilirubin and others.
- Unit conversion per assay. QC levels 1-3, Westgard rules, Levey-Jennings chart.

## 5a. Behaviour to reproduce from the app as it is (do not redesign)
- Live absorbance against time graph during kinetic analysis, updated at each reading, with countdown.
- Kinetic readings, including timed CO2 (0, 1, 2 min; 3 replicates each) and entry of manual points.
- Wavelength mode MANUAL or AUTO, with the wavelength actually used shown beside the readings.
- AUTO: scan the channels, take the highest valid absorbance, lock it for standard, blank and sample,
  store it with the calibration and result, and warn on drift.
- Calibration curve graph, Levey-Jennings chart and patient trend graph.
- The Python file itself is not to be changed.
- Proposed for AS7343: AUTO scans its channels; the 15 nm approval rule applies to the chosen channel.

## 6. Decisions from the owner
- Sensor fitted: AS7343.
- AST/ALT no longer need 340 nm.
- Wavelengths come from the reagent inserts: editable per assay and stored with the calibration.
- Add a real-time clock.
- Add suction of reagent volume for automated testing.

## 6a. Clock (proposed)
DS3231 module with coin cell on the sensor I2C bus (SDA 2, SCL 1). Set from the screen or the app
(the device runs its own access point, so no internet time). Date and time on results, QC, calibration and reports.

## 6b. Suction (proposed, to confirm)
Sipper: peristaltic pump draws the prepared reaction mixture into a flow-through cell, reads, then washes to waste.
Each assay stores aspirate volume and wash volume. Pump calibrated by weighing dispensed water.
Automatic dispensing and mixing of reagent with sample is a larger design (more pumps) and is not included.
GPIO is scarce: drive the pump through an I2C motor controller or expander on the sensor bus, with separate
motor power and common ground. Needs: flow cell in the light path, waste bottle, air/bubble check, carryover test.

## 6c. Confirmed rules
- Wi-Fi: keep the current password as default; changeable in device settings and stored (8+ characters).
- AST/ALT colorimetric: owner will create new lookup tables. Enter and store them on the device;
  the test stays blocked until its table and reference range exist.
- Standards: stored automatically after a successful run and reused for later tests. Can be repeated;
  a successful repeat replaces the stored value, a failed one does not. Show the calibration date.
- Wavelength: if the reagent wavelength is more than 15 nm from the nearest AS7343 channel, the test is
  blocked until approved. Record the approval with date, reagent wavelength and channel.
  Proposed: changing the wavelength clears the approval and the stored standard.

## 6d. Open issues
1. Suction: sipper only (recommended) or also automatic dispensing and mixing.
2. Default standard absorbances in the app are not calibrations. Block results until a real standard is run.
3. The device API has no authentication.

## 6e. Implementation notes for v2
- One `chemistry_test.ino`; the layered `src/` layout in section 3 is not done.
- Wavelength settings and approvals: ESP32 flash (`Preferences`, namespace `wl`), keyed by assay index,
  so reordering the assay table moves settings to the wrong test.
- Calibration and QC files: `/calibration_v2.json`, `/qc_v2.json`. Older values used wrong channels.
- A new blank is required after each power-up. Standards persist; the calibration date is not yet recorded.
- CO2 result is still the simple standard ratio, without the timed blank correction.
- Screen-started tests prompt for the cuvette; the app's `/setBlank` captures immediately.
- Compile risk: `lv_chart` function names differ between LVGL 9 versions.
- Bench check: AUTO may pick a turbid or icteric absorbance peak instead of the reaction peak.

## 6f. v4 changes (25 Dec 2026)
- Chart is deleted and recreated for each test (owner saw the old trace on the second test).
- Patient name added; logs are now *_v3.csv.
- No-signal readings are rejected, not saved, and show blank and sample counts.
- Open: confirm the light source and cuvette arrangement; the firmware does not switch any lamp on.

## 6g. v5 and v6 changes
- v5: name, ID, age, sex and sample type shown on patient results and the last panel record.
- v6: graph trace, border and glow coloured by wavelength; timed readings plotted in white.
- Open: 0.0 results. Cause not yet found; confirm light source and cuvette arrangement using the
  blank and sample counts shown on a rejected reading.

## 7. Phases and acceptance
1. Compile and bench test the sensor: channel map, saturation, repeatability.
2. Restore app compatibility: the three endpoints behave as in section 4.
3. Port the assay registry and calculations: PC tests match the Python results for the same inputs.
4. Calibration, QC, clock and logs: survive power cycles.
4a. Suction: volume accuracy and precision, carryover between high and low samples.
5. UI for the full assay set.
6. Method comparison against a reference analyzer before any patient use.
