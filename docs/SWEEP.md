# Sweep plan — concrete verification tasks for the handoff

Purpose: turn `HANDOFF.md` + `docs/STATUS.md` next steps into small, ordered
bench tasks with explicit pass criteria, so everyone knows what is being done,
by whom, and what evidence closes a task. This file is a **plan**, not evidence:
claims only become **[VERIFIED]** when the evidence column is filled and
`docs/STATUS.md` is updated in the same change (see `AGENTS.md` §2/§8).

How to use a sweep:

- **Owner / lab PC** runs the on-device steps and returns evidence (serial log
  excerpts, photos, HTTP responses, file listings). I cannot flash or see the
  panel from the cloud workspace.
- **Agent** reviews evidence, makes any code fix as its own focused commit
  (code + docs together), and updates `docs/STATUS.md`.
- Work sweeps **in order**. Sweep 0–1 come first; do not start refactor epics
  (section at the end) until Sweeps 1–5 pass or their defects are logged.
- Bench use only with water/standards. No patient samples until HANDOFF
  Phase 6 (method comparison) is done.

Baseline being swept (**[VERIFIED]** in `docs/STATUS.md`): commit `1cad5e7`
on `main` (handoff snapshot of the `2cd1708` tree), sketch
`chemistry_test.ino`, flash 1,722,667 B (51% of 3,342,336), globals
204,504 B (62%), ~123 KB runtime heap left, COM4 = CH340, exact FQBN in
`AGENTS.md` §5 (`PartitionScheme=default_8MB`, `USBMode=default`,
`CDCOnBoot=default`, `PSRAM=opi`, `FlashSize=16M`).

## Sweep 0 — Baseline and repo hygiene

| ID | Task | Who | Pass evidence |
| --- | --- | --- | --- |
| S0-1 | Sync lab PC sketch folder (`…\projects\chemistry_analyser\chemistry_test\`) to `origin/main` @ `1cad5e7`; confirm folder name = sketch name (`chemistry_test\chemistry_test.ino`) and old `chemistry_analyser.ino` is no longer opened/compiled | Owner | `git log --oneline -1` output/photo |
| S0-2 | Close superseded PR #2 (its `lv_conf.h` trim disables the keyboard the new UI needs; commits already in `main`). **Do not merge it** | Agent, on owner say-so | PR shows Closed, not Merged |
| S0-3 | Confirm IDE Tools match the FQBN in `AGENTS.md` §5 in the *same* sketch window used for every compile (settings are per-sketch in IDE 2.x); no `USBMode=hwcdc` builds | Owner | Tools menu screenshot or FQBN echoed by `arduino-cli compile` |

**S0 status (2026-12-24):**

- S0-2 **[VERIFIED — done by Agent]:** PR #2 closed as superseded (not merged).
  Its commits (`f8f10fe`, `77ae49f`) are not in `main` and must not be merged:
  the `lv_conf.h` trim disables `LV_USE_KEYBOARD`, which the new UI requires.
- S0-1 **repo side [VERIFIED], lab side [UNVERIFIED]:** clean tree at
  `1cad5e7` (+ this sweep plan). Lab PC still owes the `git log --oneline -1`
  evidence from `…\projects\chemistry_analyser\chemistry_test\`.
- S0-3 **[UNVERIFIED — owner to tick]:** use the mapping below in the *same*
  IDE window as the sketch you compile. If GUI settings keep resetting,
  prefer the `arduino-cli` commands in `AGENTS.md` §5 (the FQBN overrides
  per-sketch GUI state).

**S0-3 tick-list — FQBN (`AGENTS.md` §5) → Arduino IDE Tools label
(ESP32 core 3.3.12):**

| Tools menu | Select exactly |
| --- | --- |
| Board | ESP32S3 Dev Module |
| Upload Speed | 921600 |
| USB Mode | **USB-OTG (TinyUSB)**  ⚠ never “Hardware CDC and JTAG” — it claims GPIO19 (touch SDA) |
| USB CDC On Boot | Disabled |
| USB MSC On Boot | Disabled |
| USB DFU On Boot | Disabled |
| Upload Mode | UART0 / Hardware CDC |
| CPU Frequency | 240MHz (WiFi) |
| Flash Mode | QIO 80MHz |
| Flash Size | 16MB (128Mb) |
| Partition Scheme | **8M with spiffs (3MB APP/1.5MB SPIFFS)** |
| Debug Level | None |
| PSRAM | OPI PSRAM |
| Loop Core / Events Core | Core 1 / Core 1 |
| Erase All Flash Before Sketch Upload | Disabled |
| JTAG Adapter | Disabled |
| Zigbee Mode | Disabled |

## Sweep 1 — Compile, upload, boot trace

Preconditions: Sweep 0 lab side done (S0-1 sync + S0-3 tick-list/FQBN);
board plugged into the **side USB-C** port (CH340, COM4); Serial Monitor
closed during upload; only one build at a time. **[UNVERIFIED]** until the
lab evidence below is returned — the previous upload in `STATUS.md` was by
the earlier session, this sweep re-proves it on the current tree.

| ID | Task | Who | Pass evidence |
| --- | --- | --- | --- |
| S1-1 | Compile with the exact FQBN (PowerShell block below); record the sketch-size and global-variable lines | Owner | Compile tail output |
| S1-2 | Upload with the same FQBN to COM4 (`Hash of data verified.`) | Owner | Upload tail output |
| S1-3 | Capture the Serial0 boot trace (COM4, 115200) from reset; check every line of the pass checklist below | Owner → Agent logs verdict in `STATUS.md` | Full boot-log text |

### S1 Windows (PowerShell) runbook — copy/paste as one block from the sketch folder

Run from the folder containing `chemistry_test.ino` (adjust the `cd` path if
your lab layout differs). A fresh `--build-path build` recompiles LVGL and
takes minutes — let it finish untouched, and only run compile+upload once:

```powershell
$cli  = "C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
$fqbn = "esp32:esp32:esp32s3:UploadSpeed=921600,USBMode=default,CDCOnBoot=default,MSCOnBoot=default,DFUOnBoot=default,UploadMode=default,CPUFreq=240,FlashMode=qio,FlashSize=16M,PartitionScheme=default_8MB,DebugLevel=none,PSRAM=opi,LoopCore=1,EventsCore=1,EraseFlash=none,JTAGAdapter=default,ZigbeeMode=default"
cd C:\Users\ADMIN\projects\chemistry_analyser\chemistry_test
& $cli compile --fqbn $fqbn --build-path build .
& $cli compile --upload -p COM4 --fqbn $fqbn --build-path build .
```

- **S1-1 pass:** `Sketch uses … bytes (…% of 3342336)` and
  `Global variables use … bytes` print without errors (baseline at this
  source: 1,722,667 B / 51%, globals 204,504 B / 62%). On
  `file truncated` / `undefined reference` linker errors: stop, do **not**
  edit library sources — follow README Troubleshooting (clean caches) and
  send the full output back.
- **S1-2 pass:** upload tail shows `Hash of data verified.` followed by a
  hard reset via RTS. “Done uploading”-style IDE messages are not required;
  the `arduino-cli` output above is the evidence.

### S1-3 boot-trace pass checklist (Serial0, COM4, 115200)

Open the Serial Monitor (or any COM4 terminal at 115200) **first**, then
press the board's RST/EN button so capture starts at reset. Copy the whole
log from the `ESP-ROM:`/`rst:` lines to the end, observe 10 s more, tap one
UI tile, and paste the full text back.

Pass = every line appears once, in this order, with **no** reset loop:

```text
[BOOT] start
[DISP] backlight ON
[DISP] gfx->begin()
[TOUCH] probing SDA=19 SCL=45
[TOUCH] GT911 ready at 0x5D        (0x14 also acceptable; an ERROR line = fail)
[DISP] gfx ready
[BOOT] display init done
[SD] SPI.begin sck=48 miso=41 mosi=47 cs=42
[SD] SD.begin=0 or 1               (0 is acceptable here if no card inserted; Sweep 4 retests)
[BOOT] sdReady=0 or 1              (must match SD.begin)
[BOOT] blankSet=... blankRaw[8]=... sdReady=...
[CAL] boot creatinine calibrated=... stdDA=... stdAct=...
[CAL] boot co2 calibrated=... stdDA=... stdAct=...
[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: 0x39   (must list 0x39; "none" = no sensor on bus)
[SENSOR] probe 0x39 on touch bus (SDA=19,SCL=45): err=2   (0 would mean sensor on touch bus)
[SENSOR] 0x39 ID(0x5A)=0x81 (AS7343 expects 0x81) CFG0=0x..
[SENSOR] AS7343 ready
[BOOT] sensor init done            (printed only if as7343.begin() succeeded; FAILED otherwise)
[BOOT] UI built
[BOOT] WiFi AP up
[BOOT] WebServer up
[BOOT] BLE up - READY
```

Do **not** chase the `=== Belema Chemistry Analyzer … ===` banner,
`[WiFi] AP: …`, or `[SYSTEM] Ready` lines on COM4: the sketch prints those
on USB-OTG `Serial`, which is invisible on the CH340 port with the required
`USBMode=default` build. Never enable CDC/HWCDC to see them (GPIO19/touch).

Fail guides: log stops after `[BOOT] start` → display-init hang, check
`docs/HARDWARE.md` pins/timing; `[TOUCH] ERROR: no GT911…` → board was built
with `USBMode=hwcdc`/`CDCOnBoot=cdc` or SDA/SCL changed — rebuild with the
FQBN above; repeated `rst:0x8 (TG1WDT_SYS_RST)` → `setup()` hangs/crashes,
prime suspect a pin conflict (e.g. an old build with SD on GPIO26) — confirm
the flashed binary is this sketch, then report the exact stop line.

Fail guides: blank screen + watchdog loop → pin/setup hang, check
`docs/HARDWARE.md` invariants; touch not found → `USBMode=default` check;
nothing on COM4 → diagnostics must be `Serial0`, not `Serial` (USB-OTG).

## Sweep 2 — Visual pass, screen by screen (480×480)

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S2].**
Agent-side preparation below is complete (2026-12-24); the photos themselves
require the panel. Do not mark any screen verified from this document alone.

Photo protocol (Owner): board powered and booted to Home first (Sweep 1
trace clean); camera straight-on, screen filling the frame, no glare;
one photo per state, named `S2-<screen>.jpg` (keyboards: `S2-patient-kb.jpg`,
`S2-qc-kb.jpg`). Note every defect as `V-<n>` + screen + element (e.g.
`V-03 Home: status line clipped`). No code edits during the sweep itself —
fixes are separate focused commits after Agent reviews the set.

Global checks on **every** screen: dark background with readable contrast;
60 px header with title + teal subtitle, nothing clipped at the 480 px edges;
14–16 px side margins respected; bottom buttons fully on-screen; text wraps
instead of overflowing its card; list scrollbars visible where lists scroll.

| Screen (photo) | Concrete checks |
| --- | --- |
| Home | Long title “Belema Chemistry Analyzer” not clipped; status card (452×96): assay line (20 px), patient line (16 px), status line (12 px) never overlap — try the long “Panel is empty…” status text; six tiles (Assay/Patient/Panel/Calib/QC/Log) with accent strips and subtitles; Blank/Standard/Sample/Run Panel buttons (220×62) fully inside the right edge |
| Select Assay | 452×324 list: first rows readable, scroll to the last assays (CO2 rows) without clipping; row tap highlight visible (Sweep 3 confirms action); Back button |
| Patient | Card + textarea placeholder `e.g. PAT-001`; hint text wraps fully (3 lines) clear of Back; Save/Cancel (218×60) |
| Calibration | Status card text wraps; Blank/Standard buttons (218×84); hint text (2–3 lines) not covered by the Back button |
| QC | Pill info line; Target (266 px) + SD (176 px) fields level with each other; Set L1–L3 row (42 px high — note if taps feel cramped vs the 44 px guideline) and Run L1–L3 row (46 px); QC list below not clipped |
| Log | List shows latest entries or its empty state without blank-screen confusion; scroll if >1 page |
| Result | Value in Montserrat 32 fits the card (try a 3-digit value from Sweep 5); unit, `Reference: …` line, and status pill all readable, nothing collides; Done button full-width at bottom. **Dependency:** first real content photo needs a Sample run (S5-1) — until then record “placeholder only” |
| Panel Builder | Pill shows the panel count text; list rows fit; Back button |
| Panel Report | Empty state first (`S2-report-empty.jpg`), content photo after S5-4 (`S2-report-run.jpg`) |
| Patient + keyboard (`kb_patient`, text) | Keyboard (464×224, bottom) does not hide the textarea/cursor; keys legible; READY saves + returns Home, CANCEL discards (interaction proof in Sweep 3) |
| QC + keyboard (`kb_qc`, number) | Number keys only as expected; both Target and SD fields reachable (tap each); focused field still visible above the keyboard; Set/Run rows may be covered while typing — note whether any essential control is unreachable |

| ID | Task | Who | Pass evidence |
| --- | --- | --- | --- |
| S2-1 | Photos: Home, Select Assay, Calibration, Log, Panel Report (empty) — keyboard hidden | Owner photos → Agent defect list | Photo set + defect IDs |
| S2-2 | Photos: Patient and QC with keyboard hidden **and** shown (fields still visible while typing?) | Owner photos → Agent | Photo set + defect IDs |
| S2-3 | Content photos after Sweep 5: Result with a real value, Panel Report after a panel run | Owner (with S5) | `S2-result-run.jpg`, `S2-report-run.jpg` |

Pass = all S2-1/S2-2 photos received, every screen checked against the table
above, defects logged with IDs, and `STATUS.md` updated by Agent. A screen
with a logged defect is “photographed, fix pending” — not passed.

## Sweep 3 — Touch and keyboard interaction

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S3].**
Script prepared 2026-12-24 from `chemistry_test.ino` (GT911 `readTouch`,
keyboard handlers §11). Expected outcomes below marked *(from code)* are
predictions to confirm on the panel, not verified results.

Preconditions: Sweep 1 boot clean (Home visible); Serial0 monitor (COM4,
115200) open to capture `[TOUCH] PRESS` logs — note the sketch logs **one
line per press transition**, so hold-and-drag produces a single log line.
Select **Sodium** (endpoint, instant) as the active assay before any Sample
tap in S3; a kinetic assay would run 30–120 s in `runKinetic` by design
(Sweep 5).

| ID | Task | Who | Pass evidence |
| --- | --- | --- | --- |
| S3-1 | Coordinate sweep: tap 9 points (~20 px inset corners, edge midpoints, centre); record each `[TOUCH] PRESS x=… y=…`. Expected *(from code)*: values in 0–479, x grows left→right, y grows top→bottom (TL small/small, TR large/small, BL small/large, BR large/large, centre ~240/~240); one log per tap, second log only after release + re-tap | Owner | 9-row coordinate table + serial excerpt |
| S3-2 | Navigation matrix: every control below responds and lands where stated; no dead buttons anywhere | Owner | Matrix ticked per control + defects `T-xx` |
| S3-3 | Patient keyboard script (steps below) | Owner | Serial/screen evidence per step |
| S3-4 | QC number-keyboard script (steps below) | Owner | Evidence + defects |
| S3-5 | List scrolling: Assay (28 rows, tap last row), Panel add/remove, Log/QC empty states | Owner | Outcome per list |
| S3-6 | Sample→Result→Done navigation loop on Sodium (endpoint) | Owner | Result screen value + return Home |

**S3-1 fail signatures to report verbatim:** axes swapped (TR tap logs small
x / large y), mirrored X or Y, dead corners/edges, coordinates ≥480 (code
ignores out-of-range taps — a corner that does nothing while logging nothing
is a finding, T-…), or multiple PRESS lines for one tap.

**S3-2 navigation matrix** *(from code — confirm each)*:

- Home tiles: Assay→Select Assay · Patient→Patient (field prefilled with the
  saved ID) · Panel→Panel Builder · Calib→Calibration · QC→Quality Control ·
  Log→System Log.
- Select Assay row tap → sets active assay and **returns Home immediately**
  (Home assay line changes; reopening the list shows that row teal + “(active)”).
- Panel Builder: tap an assay under “Add assay” → pill count +1, row moves to
  the amber “In panel” section; tap an in-panel row → removed, count −1.
- Patient screen has **no Back button**: Save → Home with the trimmed ID;
  Cancel (screen button) → Home **without** saving.
- Calibration: Blank and Standard buttons respond (status card text changes);
  Back → Home with refresh. (Real blank/standard correctness is Sweep 5.)
- QC: Set L1/L2/L3 give the green “saved” pill; Run L1–L3 are Sweep 5 (S3
  only notes they respond without freezing beyond a normal assay read);
  Back hides the keyboard and returns Home.
- Log / Panel Report: Back → Home. Result: Done → Home.

**S3-3 Patient keyboard (`kb_patient`, text mode) script:**

1. Open Patient (Home initially shows `Patient: (none)`). Tap the textarea →
   keyboard shows; record its keys (shift? 123 mode? READY/CANCEL labels).
2. Type `PAT-001`. Tap keyboard **CANCEL** → *expected (from code)*: keyboard
   hides, you **stay on the Patient screen**, the typed text is **not**
   reverted, and nothing is saved yet.
3. Reopen the keyboard, change the text to `PAT-002`, tap keyboard **READY**
   → *expected*: keyboard hides, screen returns **Home**, Home shows
   `Patient: PAT-002`.
4. Reopen Patient → field is prefilled `PAT-002`. Edit it to `PAT-003`, tap
   the screen **Cancel** button → Home still shows `PAT-002`.
5. Clear the field completely, tap **Save** → Home shows `Patient: (none)`.
   Record each outcome; any mismatch (e.g. CANCEL navigating away, READY not
   saving) is a `T-…` defect. Also note max-length behaviour at 32 chars.

**S3-4 QC number keyboard (`kb_qc`, number mode) script:**

1. QC pill initially shows the assay name + L1/L2/L3 run counts.
2. Tap **Target**, enter `100.5`, tap READY → *expected*: keyboard hides, you
   stay on QC, Target still shows `100.5`. Tap **SD**, enter `2.5`, READY.
3. **Binding test:** tap SD first, type `3`, READY; then tap Target and READY
   without typing. Confirm the `3` landed in SD only (reopen each field).
4. Tap **Set L1** → pill turns green “Level 1 target and SD saved”. Note:
   the saved numbers themselves are not displayed by this screen afterwards.
5. **Empty-input probe:** clear both fields (backspace all), tap **Set L2** →
   *expected (from code)*: pill **still** says saved, because empty text is
   converted with `toFloat()` = 0.0 and stored. Record as defect `T-…` if
   observed (no validation). Restore sane values afterwards.
6. **Huge-input probe:** enter `9999999999` (field max 10 chars), Set L3 →
   record stored/displayed behaviour and confirm no crash/freeze.
7. **Keyboard CANCEL probe:** type `555` in Target, tap keyboard CANCEL →
   *expected*: keyboard hides, stays on QC, field keeps `555` (not reverted).

**S3-5 lists:** scroll Assay to the bottom and tap the last row (CO2
Endpoint) → Home shows it active. In Panel, add two assays, remove the
first, confirm by name that the correct one was removed (removal is by list
position). Log screen initial states: with no card expect “SD card not
ready - logs unavailable”; QC list with no runs expects “No QC runs recorded
for this assay”.

**S3-6 loop:** with Sodium active, tap **Sample** on Home → Result screen
(record the displayed value/unit/range/status exactly as shown, whatever
cuvette is fitted) → **Done** → Home. This proves navigation only; assay
correctness is Sweep 5.

Pass = coordinate table 9/9 monotonic, navigation matrix fully ticked,
S3-3/S3-4 outcomes match (or defects logged `T-01…` with the exact step),
list scroll/tap behaviour recorded, and the serial PRESS excerpts returned.
Agent updates `STATUS.md` and turns each `T-…` defect into its own fix task.

## Sweep 4 — SD card and persistence

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S4].**
Script prepared 2026-12-24 from `initSD`/`logResult`/`saveReport`/
`saveCalibration`/`saveQC` (§6 STORAGE). Outcomes marked *(from code)* are
predictions to confirm on the card, not verified results.

Preconditions: a **FAT32** microSD (use ≤32 GB, or format larger cards with a
FAT32 formatter — the SD library cannot read exFAT); board **powered off**
when inserting/removing the card (SD is initialised once at boot, no hot-swap
support); first, back up anything already on the card. Before S4-5d, copy the
whole card contents on the PC as the restore point.

| ID | Task | Who | Pass evidence |
| --- | --- | --- | --- |
| S4-1 | Boot with card seated: expect `[SD] SPI.begin sck=48 miso=41 mosi=47 cs=42`, `[SD] SD.begin=1`, `[BOOT] sdReady=1`; Home status shows `SD: OK` (and `Sensor: OK` once the AS7343 is detected) | Owner | Boot excerpt + Home photo |
| S4-2 | Fresh-card first boot, then trigger writes in order a–f below, listing the card (PC reader) after boot and after step f | Owner | File listings + full text of the 4 files |
| S4-3 | Power-cycle reboot **with the card still in**; confirm what persisted (and what did not) per the expected table below | Owner | Boot excerpt + Home/Log/QC and `/assays` evidence before vs after |
| S4-4 | Reboot with **no card** (power off to remove): `SD.begin=0`, `sdReady=0`, Home shows `SD: NO` (and `Sensor: NO` until the AS7343 is detected), UI still runs with no reset loop | Owner | Boot excerpt + Home photo |
| S4-5 | Failure/edge probes a–d below (no-card writes, corrupt JSON, long log, comma in patient ID) | Owner | Excerpts + defects `C-xx` |

**S4-2 write triggers, in order** *(file behaviour from code)*:

- **First boot alone** creates only `measurements.csv`
  (`timestamp,patient_id,assay,result,unit,status`) and `reports.csv`
  (`timestamp,patient_id,panel,assay,result,unit,status`) — header line
  only, and only if each file is missing. `calibration.json`/`qc.json` do
  **not** exist yet.
- **a. Blank** (Home or Calibration) → `calibration.json` created:
  `blankSet:true`, `blankRaw` with 18 numbers, 28 assay objects initially
  `calibrated:false`.
- **b. Standard on Sodium** (endpoint, fast) → same file rewritten,
  sodium `calibrated:true` with non-zero `stdAbs`/`stdConc`.
- **c. Sample on Sodium** with a patient ID set (e.g. `PAT-001`) →
  `measurements.csv` gains one row:
  `<millis_since_boot>,PAT-001,sodium,<value 4dp>,<unit>,<status>` — note the
  “timestamp” is `millis()` (no RTC yet, Epic B), so it restarts near 0 after
  every reboot. Record the actual row.
- **d. QC Set L1** (Target `100.5`, SD `2.5`, from Sweep 3) → `qc.json`
  created; sodium `L1` has `target:100.5`, `sd:2.5`, `set:true`, `data:[]`.
- **e. QC Run L1** → `qc.json` rewritten with one `data` entry
  `[value, target, sd, pass, ts]`; `ts` is also `millis()`.
- **f. Panel run** (2 endpoint assays, e.g. Sodium + Urea) → `reports.csv`
  gains 2 rows sharing one timestamp, panel name `Custom panel (2 assays)`.

**S4-3 persistence expectations after reboot** *(from code)*:

| After reboot | Expected |
| --- | --- |
| Home status line | `Blank: OK` (blankSet persisted), `Sensor: OK`, `SD: OK`, panel count **0** (panel is RAM-only) |
| Sodium result without re-blanking | Works from stored blank + standard (proves `calibration.json` reload) |
| Log screen | Previous `measurements.csv` rows visible (last 20) |
| QC screen/list | L1 target/SD and the S4-2e entry still shown (proves `qc.json` reload) |
| Panel Report screen | **Empty history** — report list is RAM-only (`lastPanelRun` is not reloaded), even though `reports.csv` on the card has the rows. Record as finding `C-…`, not a pass. |

**S4-5 failure/edge probes** *(expected from code — record actual behaviour)*:

- **a. No-card writes (from S4-4 state):** tap Blank, Standard, QC Set/Save
  purposes and run a Sample. *Expected:* the UI still claims success (e.g.
  QC pill “saved” in green) because every save/log function returns silently
  when `sdReady=0`; **nothing is written**. Then power off, insert the S4
  card, reboot — the no-card Blank/Standard/QC values must be gone. Log the
  misleading-success behaviour as `C-…`.
- **b. No-card Log screen:** expect the single line
  “SD card not ready - logs unavailable”.
- **c. Corrupt-JSON probe (only with the backup from Preconditions):** edit
  `calibration.json` on the PC to invalid JSON (e.g. truncate it), reboot →
  *expected:* loads fail silently to defaults (`Blank: NO`, `Sensor: OK/NO` from the boot probe, nothing
  calibrated), no crash loop. Restore the backup, reboot, confirm recovery.
- **d. Long-log probe:** run Sample a few more times until
  `measurements.csv` exceeds ~2 KB, open Log → *expected:* last 20 lines
  shown; note if the first displayed line is garbled (the reader seeks to
  `size-2048` without aligning to a line boundary).
- **e. Comma probe:** set patient ID to `A,B`, run a Sample, inspect the new
  CSV row on the PC → *expected:* the comma shifts the columns (no quoting/
  escaping in `logResult`). Record as `C-…`.

Pass = S4-1 boot lines, S4-2 six-step file evidence (listings + full file
texts), S4-3 table confirmed row by row, S4-4 no-card boot, and S4-5
outcomes recorded (defects `C-01…` where behaviour diverges from the
expectations above). Agent updates `STATUS.md`; `C-…` items become Epic B
inputs (RTC timestamps, write-failure feedback, CSV escaping, report reload).

## Sweep 5 — End-to-end workflow smoke tests (bench standards/water only)

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S5].**
Script prepared 2026-12-24 from `ASSAYS[]`, `calculateEndpoint`/
`calculateKineticFactor`/`calculateKineticRatio`, `runKinetic`,
`performBlank`/`performStandardCalibration`/`measureAssay`, `runQCCheck`/
`evalWestgard`. Outcomes marked *(from code)* are predictions to confirm.

Safety/scope: water and commercial standards only — **no patient samples**
until HANDOFF Phase 6 (method comparison). Use the same cuvette type and
orientation for blank/standard/sample; during a kinetic run the cuvette
must stay exactly in place between the timed reads. Record in every
session header: date, firmware file/commit, SD card ID, reagent +
standard lots/expiry, cuvette type. Kinetic runs show the live analysis
overlay (header "Analysis", elapsed-seconds countdown, scatter chart)
while waiting; the overlay/countdown/chart are redrawn by the `waitForMs()` loop
(`lv_refr_now(NULL)` every 50 ms; `lv_timer_handler()` is a no-op inside the button
callback) — time each run with a phone stopwatch and report actual vs
expected seconds.
If no blank was captured, absorbance reads 0.0 — an all-zero session means
“redo Blank”, not “sensor dead”.

Suggested sessions: **A** = S5-0…S5-3 · **B** = S5-4…S5-6 · **C+** = S5-7
matrix (endpoints first, then kinetics).

| ID | Task | Who | Pass evidence |
| --- | --- | --- | --- |
| S5-0 | Preflight: SD card in (`SD.begin=1`), patient ID `PAT-001` set, active assay selected via Select Assay, blank cuvette fitted; tap Blank once and confirm Home `Blank: OK` | Owner | Session header + Home photo |
| S5-1 | Urea endpoint full loop (§ below) incl. pre-standard probe | Owner → Agent computes recovery | Result values/photos, `calibration.json` urea object, log rows |
| S5-2 | AST generic kinetic: Standard (60 s) → Sample = same standard (60 s) | Owner → Agent computes recovery vs 40 U/L | Timings, result, `calibration.json` ast object |
| S5-3 | Creatinine ratio: pre-standard probe → 177 µmol/L Standard (120 s) → same standard as Sample (120 s) | Owner → Agent computes recovery vs 177 | Timings, both results, `calibration.json` creatinine object |
| S5-4 | CO2 kinetic ratio (Session B; skip-mark with reason if no CO2 standard/reagent) | Owner → Agent computes recovery vs 25 | Timings, results, `calibration.json` co2 object |
| S5-5 | Panel (endpoint-only): add Sodium+Urea+Calcium, remove Urea, run panel; check Report screen + `reports.csv` | Owner | Report photo + 2 csv rows |
| S5-6 | QC/Westgard on Sodium: no-target probe → Set L1 140/2.0 → water run → standard run → repeat runs | Owner → Agent checks z/rules | Pill text/photos, QC list, `qc.json` entries |
| S5-7 | Full 28-assay matrix (table below), one row per assay | Owner → Agent verifies status/recovery | Completed matrix + file excerpts |

**S5-1 Urea (endpoint) script.** Select Urea. **Probe first:** tap Sample
*before* any Standard → *expected (from code)*: a non-zero result using the
table defaults (`stdAbs` 3.3 / `stdConc` 7.14) — results are **not** blocked
pre-calibration (HANDOFF §6d finding to record). Then: Blank → Standard
(Urea standard fitted) → Sample with distilled water (expect ≈0 → badge
`LOW` vs 2.5–7.8) → Sample with the Urea standard as “sample” (Agent:
recovery = result ÷ 7.14 × 100%). After each Sample: Done → Home, open Log
and confirm the row. Record every displayed value/unit/`Reference:` line.

**S5-2 AST (generic kinetic, factor method).** Select AST. Standard tap:
reads, waits **60 s** (analysis overlay shown), reads again. Then Sample
with the same AST standard another 60 s. *Expected (from code):* `calibration.json` ast =
`kineticFactor:1746, stdDeltaA:<measured>, stdActivity:40, calibrated:true`;
activity = ΔA×1746 (per-minute normalised). Agent: recovery vs 40 U/L.
Optional third run: water as sample (expect ≈0 after 60 s) if time allows.

**S5-3 Creatinine (ratio method, special timing).** Select Creatinine.
**Probe:** Sample before Standard → *expected*: `0.00` (ratio guard:
no stored `stdDeltaA` yet). Standard run with 177 µmol/L standard fitted:
UI shows the analysis overlay while waiting, reads at **30 s** and **120 s**
(2 min total — do not touch the
cuvette). Confirm `calibration.json`: `stdActivity:177`,
`stdDeltaA:<recorded, signed — verbatim>`, `calibrated:true`. Sample run
with the same standard (another 120 s): *expected* a result near 177 if ΔA
reproduces; Agent computes recovery %. A zero/negative `stdDeltaA` is a
finding to photograph/log (`W-…`), not a reason to re-tap blindly.

**S5-4 CO2 kinetic (ratio, reversed sign).** Select CO2 (Kinetic) — not
CO2 (Endpoint). Standard: reads at 0 s, 60 s (discarded), 120 s;
ΔA = A0−A120 *(from code)*. Sample with the CO2 standard (25 mmol/L):
another 120 s; Agent: recovery vs 25. If no CO2 standard/reagent is
available, mark the row `DEF — no standard`, never substitute co2_end.

**S5-5 Panel (endpoints only).** Patient `PAT-001` set. Panel Builder: add
Sodium, Urea, Calcium; remove Urea (pill/Home count = 2). Home → Run Panel
(instant for endpoints) → Report rows `Name: value unit [STATUS]` with
coloured borders; `reports.csv` gains 2 rows with one shared ms timestamp.
Kinetics in a panel would each run for their intervals (each with its own
analysis overlay) — excluded from this smoke by design.

**S5-6 QC / Westgard (Sodium, endpoint).** (a) *No-target probe:* QC →
Run L1 before any Set → *expected (from code)*: green pill
`L1 = <v>  OK No target/SD` and a PASS entry — record verbatim as a finding.
(b) Set L1 Target `140`, SD `2` (Sweep 3 script). Run L1 with **water**
fitted → *expected*: huge negative z → red `REJECT 1-3s`. Run L1 again with
**Sodium standard** fitted → z near 0 → `OK`, list row `L1 <v> z=… PASS`.
(c) Run L1 with water twice more → record the exact rule text each time;
*expected from code:* `2-2s` once two same-side z>2 history points exist,
then `3-1s` — note `AGENTS.md` lists a `4-1s` rule the code does not
implement (it implements 3-1s); report the strings actually shown as
`Q-…` mismatches. Agent verifies z = (value−target)/sd for every entry and
the `qc.json` `data` arrays `[value,target,sd,pass,ts]`.

**S5-7 Full assay matrix** (after S5-1…S5-6 pass or are defect-logged).
Per assay, in table groups — endpoints first (20: sodium, potassium,
chloride, bicarbonate, calcium, magnesium, phosphate, urea, uric_acid, tc,
hdl, tg, ast_color, alt_color, tbili, dbili, tprotein, albumin,
haemoglobin, co2_end), then kinetics (8: creatinine, ast, alt, alp, ggt,
amylase, lipase, co2; allow ~2 min per kinetic standard+sample, 4 min for
creatinine/co2). Per row record: Blank ✓ · Standard saved (file excerpt) ·
Sample-water value · Sample-standard value · badge shown · Log row present.
Agent verifies per row: badge matches `determineStatus` for the recorded
value/range, recovery for standard-as-sample, and the known code paths —
lookup assays (ast/alt_color) ignore `stdAbs`; bilirubin is factor-only
(185/246, `stdConc` stays 0); co2_end returns 0 before its Standard
(table `stdAbs=0`); factor kinetics reuse the table factor after calibration.

Pass = S5-0…S5-6 evidence returned with timings, recoveries computed by
Agent, `W-…`/`Q-…` defects logged, and each S5-7 matrix row completed or
explicitly `DEF — reason`. A workflow that displays a result but writes no
log/calibration row is a fail for that task, not a pass.

## Sweep 6 — Sensor bench characterisation (HANDOFF Phase 1)

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S6].**

Owner supplies the readings; Agent computes statistics and records verdicts.
All readings via the HTTP API from a browser/phone joined to the AP
(`Belema Chemistry Analyzer`, 192.168.4.1) — e.g.
`http://192.168.4.1/calculate?wavelength=515` returns
`{"absorbance":…,"wavelength":…,"blank_set":…}` (the BLE `GET /calculate…`
command returns the same maths). Water and developed standards only.

> **Code-predicted headline — S6-1 exists to confirm or refute it.** The
> Adafruit library runs the AS7343 in 18-channel auto-SMUX mode and
> `readAllChannels()` burst-reads the data registers **in hardware SMUX
> order**: FZ 450, FY 555, FXL 600, NIR 855, Clear×2, F2 425, F3 475,
> F4 515, F6 640, Clear×2, F1 405, F7 690, F8 745, F5 550, Clear×2
> (indices 0–17). The firmware's `WAVELENGTHS[12]` =
> {405,425,450,475,515,550,555,600,640,690,745,855} assumes sorted order.
> If both hold, **every index 0–11 is a different physical wavelength than
> its name** (predicted table in S6-1) and no assay currently reads its
> intended photodiode — the true 405/550/690/745 channels sit at indices
> 12–15, unreachable via `wavelengthToChannel()` (which only scans 0–11).
> Single-point-calibrated endpoints can still recover their own standard
> on the wrong channel (Sweep 5 may pass), but sensitivity/selectivity,
> kinetic factors and lookup tables cannot be trusted until the mapping
> is fixed. Fixing it is out of scope for this sweep (separate commit;
> Epic A input) — Sweep 6 proves the true map on the bench.
>
> **Update 2026-12-25:** firmware now maps `WAVELENGTHS[]` through
> `WAVELENGTH_RAW_INDEX[12]` (e.g. 515 nm → `raw[8]` F4, 405 nm → `raw[12]` F1)
> and uses the library's one-shot `readAllChannels()`; see `docs/HARDWARE.md`.
> The predicted R-01 mismatch is therefore fixed in code (compile-verified, not
> yet flashed); S6-1 remains the hardware confirmation that the library order
> and the physical channels agree.

### S6-0 Session header + pipeline sanity (10 min)

Record: date/time, flashed commit (from Sweep 1 evidence), lamp type
actually fitted, lamp warm-up ≥2 min before readings, cuvette type/path
length, SD card inserted (needed for `calibration.json` blankRaw in S6-1).

1. `GET /status` — paste the JSON. Expect `"status":"ready"`; note `blank`,
   `sd_card`, `assay`.
2. **Pre-blank probe** (only if step 1 shows `"blank":false`, i.e. no blank
   loaded from SD): with a water cuvette seated,
   `GET /calculate?wavelength=515` before any Blank this boot. Expected per
   code: `absorbance 0.000000`, `blank_set:false` (`rawToAbsorbance` returns
   0 when `!blankSet`). Non-zero → `R-06`. If `"blank":true` (loaded from
   SD), skip and note it.
3. **Timing:** time 3 consecutive `/calculate` calls. Expected ≪1 s each
   (18CH integration ≈150 ms + HTTP overhead). ≥2 s/call or timeouts →
   `R-06`. Note whether rapid repeats return bit-identical absorbance
   (possible stale latch via the firmware's 500 ms `dataReady` timeout
   path reads anyway) — note only, unless readings never change when the
   cuvette swaps (S6-1 would expose that).
4. **Blank:** seat the water cuvette, `GET /setBlank` (or Home→Blank), then
   `/calculate` at 405/515/600 on the *same* cuvette. Expected:
   `blank_set:true`, absorbance ≈0.000000 at all three (self-blank; note
   negatives clamp to 0 in code).
5. Paste `blankRaw[18]` from `calibration.json` (SD card on PC, per
   Sweep 4). Reference expectations: indices 4,5,10,11,16,17 are Clear
   photodiodes → highest counts under a white source; index 3 (NIR) low
   under a visible LED. Any firmware-used channel with blank ≥65000 counts
   → no measurement headroom (`R-02`; gain 256× + lamp intensity — noted
   here, any gain change is Epic A).

### S6-1 Channel-map verification — which physical wavelength does each firmware setting read?

For each coloured cuvette below, read **all 12 nominal wavelengths**
(405, 425, 450, 475, 515, 550, 555, 600, 640, 690, 745, 855) and tabulate
absorbance. Minimum two cuvettes with different absorption peaks; three
preferred. Mark cuvette orientation and keep it consistent.

| Cuvette | Expected absorption peak |
| --- | --- |
| Creatinine standard, developed per S5-3 | ≈505–515 nm (Jaffé product) — the anchor |
| Urea standard, developed per S5-1 | Record colour/reagent; Agent identifies the peak from the pattern |
| One more standard with a distinct colour from stock (e.g. haemoglobin or bilirubin — record which) | Per its chemistry; Agent maps from pattern |

Expected **if the firmware table were correct:** absorbance peaks at the
assay wavelength and falls to ≈0 at distant settings.
Expected **per the code reading above:** peaks shifted per index — e.g.
the creatinine standard should be *strongest at the "640" setting* (index
8 = F4 515 nm), while "515"/"550"/"745"/"855" (Clear channels) respond
together, broadband and roughly equal, to *every* coloured cuvette, and
"475" (NIR) stays near zero for visible dyes.

Predicted index map (firmware nominal → physical photodiode):

| Index | Nominal | Physical (predicted) | Index | Nominal | Physical (predicted) |
| --- | --- | --- | --- | --- | --- |
| 0 | 405 | FZ 450 | 6 | 555 | F2 425 |
| 1 | 425 | FY 555 | 7 | 600 | F3 475 |
| 2 | 450 | FXL 600 | 8 | 640 | F4 515 |
| 3 | 475 | NIR 855 | 9 | 690 | F6 640 |
| 4 | 515 | Clear TL c1 | 10 | 745 | Clear TL c2 |
| 5 | 550 | Clear BR c1 | 11 | 855 | Clear BR c2 |

Agent verdicts each index from your tables (+ blankRaw ordering from
S6-0) and records the confirmed map in `docs/HARDWARE.md`. Any index
disagreeing with its nominal wavelength → `R-01`. Assay→index for
reference: sodium 415→0, potassium 425→1, chloride 450→2,
bicarbonate/urea 475→3, calcium/creatinine/co2_end 515→4, the 550 nm
assays→5, ast_color/alt_color 555→6, the 600 nm assays→7, albumin
640→8, ast/alt 690→9, the 405 nm kinetics→0. Do not trust assay-table
factors/lookups until the fix lands — Sweep 5 endpoint recoveries do not
clear this.

Return: 12-value table per cuvette + cuvette identities.

### S6-2 Saturation / Beer–Lambert linearity

Use the developed standard with the strongest absorbance from S6-1
(usually creatinine). Serially dilute the *developed* solution with
distilled water: 100%, 50%, 25%, 12.5%, 6.25%, 0% (water). At each step
read absorbance at (a) its assay-wavelength setting and (b) the physical
channel S6-1 proved true for that peak. Agent checks A ∝ concentration
(halving per dilution) and locates any plateau (stray light / ADC clip).
Plateau at low A or steps that stop halving → `R-03`. This also shows
which setting behaves better — evidence for the `R-01` fix.

Return: dilution + two absorbance columns per step.

### S6-3 Repeatability (10×)

Cuvette seated throughout; 10 readings ≈2 s apart:

- Water cuvette at settings 405, 475, 515, 550, 600, 690 (6 series × 10).
- Strongest standard cuvette (undisturbed) at its assay setting **and**
  at its S6-1 true channel.
- 10 further standard readings, **removing and reseating** the cuvette
  each time, at the assay setting (repositioning error).

Agent computes mean/SD/CV per series. Blank absorbance ≈0 → CV is
meaningless there; judge blanks by SD of A, standards by CV. Suggested
engineering flags for owner confirmation (engineering repeatability
only, not clinical limits): blank SD_A > 0.002, standard CV > 2%, or
reseat series clearly worse than seated → `R-04`.

Return: the raw 10-value series per condition (paste numbers).

### S6-4 Drift (15 min)

Water cuvette seated, device powered, lamp on. Read at t = 0, 1, 2, 5,
10, 15 min at settings 515 and 600 (add the S6-1 true peak channel if
different). Include one reading within the first 10 s after power-on
(warm-up behaviour). Agent fits slope (A/hour) against the S6-3 blank
SD; drift that would materially move a low-level result → `R-05`.

Return: timestamped readings.

### S6-5 Ambient-leak probe (optional — only if the holder admits room light)

Water cuvette seated and blanked; read at an assay setting with
(a) holder covered as in normal use, (b) cover opened / bench light
shone at the holder. Absorbance shift → ambient sensitivity (`R-07` if
material). Skip if the optical path is enclosed.

**Close-out:** Agent appends the confirmed channel map to
`docs/HARDWARE.md`, statistics tables and the defect list
(`R-01` channel-map mismatch, `R-02` blank clip/headroom, `R-03`
saturation plateau, `R-04` repeatability, `R-05` drift, `R-06` pipeline
guard/timing, `R-07` ambient leak) to this section/`STATUS.md`; Epic A
inherits the mapping fix (code map landed 2026-12-25: `WAVELENGTH_RAW_INDEX`,
see `docs/HARDWARE.md`; S6-1 still confirms it on hardware). Sweep 6 passes
when the true map is proven and repeatability/drift are quantified — not merely
when they look small.

## Sweep 7 — Heap and stability

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S7].**
Needs the S7-0 logging build first; everything after that is measurement.

Context (verified 2026-12-24): the sketch has **no heap instrumentation at
all** — no `ESP.getFreeHeap()`, `lv_mem_monitor()`, or watchdog/reset
reporting anywhere. Known memory facts: globals 204,504 B (62% of internal
RAM, Sweep 1 build figures), LVGL pool `LV_MEM_SIZE` 128 KB in internal
RAM, JSON documents up to 4096 B, `qcData`/`lastPanelRun` vectors growing
in RAM, and kinetic waits (creatinine 30 s + 90 s; CO₂ 60 s + 60 s; other
kinetics 60 s) running through `waitForMs()` (loop: `analysisUpdateCountdown()`,
`lv_refr_now(NULL)`, `delay(50)` — `lv_timer_handler()` is a no-op inside the event
callback, so only the overlay/countdown/chart render; LVGL timers, touch and the tick
keep stalled), so HTTP and BLE still stall (main
`loop()` not serviced while `runKinetic` executes inside the triggering
handler/callback). Expect `[HEAP]` log
gaps then; a gap ending in a fresh `[BOOT]` instead of resumed lines
means a watchdog/driver reset).

### S7-0 Heap-logging build (Agent patch → Owner compile/upload; D-S7-0)

One focused change (own commit), flashed via the Sweep 1 runbook; record
the new compile sizes in `STATUS.md`. Capture for all phases below is
Serial0 (COM4, 115200) logged to a file for the whole session — IDE Serial
Monitor save, or `arduino-cli monitor` redirected in PowerShell (never
while the IDE monitor holds COM4).

1. `lv_conf.h`: `LV_USE_MEM_MONITOR 0 → 1` (enables `lv_mem_monitor()`;
   no on-screen widget is created).
2. `chemistry_test.ino`:
   - Add `#include <esp_heap_caps.h>`.
   - File-scope near `blankSet`: `RTC_NOINIT_ATTR uint32_t bootCount;`
     (survives watchdog resets, not power loss — exactly the soak case).
   - In `setup()`, immediately after `Serial0.begin(115200);`:
     ```cpp
     bootCount++;
     if (bootCount > 10000) bootCount = 1;  // garbage after true power-on
     Serial0.printf("[BOOT] count=%u\n", (unsigned)bootCount);
     ```
   - In `loop()`, after `lv_timer_handler();` (reuse the existing `now`):
     ```cpp
     static uint32_t lastHeapLog = 0;
     if (now - lastHeapLog >= 10000) {
       lastHeapLog = now;
       lv_mem_monitor_t mon;
       lv_mem_monitor(&mon);
       Serial0.printf("[HEAP] free=%u min=%u maxalloc=%u psram=%u lvfree=%u lvbig=%u lvfrag=%u tick=%lu\n",
         (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
         (unsigned)ESP.getMaxAllocHeap(),
         (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
         (unsigned)mon.free_size, (unsigned)mon.biggest_free_size,
         (unsigned)mon.fragmentation_pct, (unsigned long)now);
     }
     ```
   Serial0 only — never `Serial` (GPIO19/touch invariant). No `String`
   allocation in the log path. Keep-or-revert is decided at close-out
   (recommendation: keep — a 10 s Serial0 line is harmless and the boot
   counter is permanent reset evidence); record the decision.
3. Compile + upload per Sweep 1; paste the size lines + first minute of
   serial (`[BOOT] count=`, first `[HEAP]` lines) as S7-0 evidence.

### S7-1 Baseline states

From a fresh boot (note the `[BOOT] count=`), record the nearest `[HEAP]`
line at each state: (a) idle Home, 2 min; (b) phone joined to the AP,
idle 1 min; (c) BLE central connected, idle 1 min (if available);
(d) each screen opened once (Assay, Patient, Panel, Cal, QC, Log,
Result, Report); (e) patient keyboard open; (f) QC keyboard open;
(g) after one Sodium Sample; (h) after one AST kinetic. All screens and
keyboards are built once in `setup()`, so (d)/(e)/(f) deltas should be
≈0 — a persistent step-down after returning Home is a leak candidate
(`H-01`/`H-02`).

Return: state-labelled `[HEAP]` lines.

### S7-2 UI-cycling soak (~15 min)

Repeat ×20: Home → Assay list → pick an assay → Home → Patient (keyboard
open/type/CANCEL once per loop) → QC (keyboard once per 4 loops) → Log
screen → Panel (add/remove an item) → Home. Then open the Log screen ×5
in a row. Watch the live serial: any repeated `[BOOT]` line mid-soak is
a reset (`H-03`) — note the screen you were on.

Return: the session log (or every `[HEAP]`/`[BOOT]` line). Agent computes
drain (B/min), `maxalloc` fragmentation trend, LVGL pool trend, resets.

### S7-3 Assay-run soak

- Sodium Sample ×10 (water/standard per Sweep 5 stock).
- AST kinetic ×3 — expect a ~60 s `[HEAP]` gap each (loop not serviced during
  the wait; LVGL pump keeps LVGL/touch live); lines must resume after with
  **no** new `[BOOT] count=`.
  A reset here → `H-03` and raises Epic C priority.
- Creatinine kinetic ×1 — the longest wait (~120 s); same watch.
- QC Run ×5 (L1 with water — `qcData` vectors grow by design; expect
  small stepwise use, no cliff).
- Panel run ×3.

Return: `[HEAP]` lines bracketing each run + notes/photos of any freeze
or reboot, naming the step you were on.

### S7-4 API/storage load

Phone/PC on the AP; **never during a kinetic** (the main `loop()` is not
serviced while a kinetic wait is in progress; LVGL/touch keep running via
the `waitForMs()` pump). Record `[HEAP]` before
and after each series; expect all-200s and flat heap:

```powershell
1..100 | ForEach-Object { (Invoke-WebRequest -UseBasicParsing "http://192.168.4.1/calculate?wavelength=515").StatusCode } | Group-Object | Select-Object Name, Count
```

Plus `/assays` ×20, `/status` ×20, `/setBlank` + a Standard save ×5. A
per-call step-down → `H-02`. (If `/assays` JSON ever truncates, note it —
Sweep 8 owns payload completeness; the 2048 B doc for 28 entries is
tight.)

Return: status-code counts + bracketing `[HEAP]` lines per series.

### S7-5 Idle endurance (60 min)

Powered on the Home screen, untouched, logging the whole hour. Pass
evidence: a `[HEAP]` line every ~10 s all hour, `bootCount` unchanged,
no `[BOOT]` repeats, free/LVGL figures flat within noise. (Optional
overnight extension — owner's choice.)

**Close-out:** Agent computes per-phase drain rates, min-free margins
(internal heap and the 128 KB LVGL pool), fragmentation trend
(`maxalloc`/`lvbig`), and reset count from your logs; results + defects
(`H-01` sustained drain in a phase, `H-02` per-call/per-screen leak,
`H-03` reset/watchdog, `H-04` LVGL pool pressure, `H-05` PSRAM
exhaustion) recorded here/`STATUS.md`. Pass = no resets or failed
allocations and no monotonic drain beyond an owner-confirmed noise band
(suggested investigation trigger: >1 KB/min sustained in any phase). If
LVGL free heap gets low, the fix is a separate scoped change
(`LV_MEM_SIZE` 128→96 KB and/or font trim per `docs/UI.md`) — never by
disabling widgets this UI uses.

## Sweep 8 — Device API compatibility (HANDOFF §4; verify-first)

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S8].**

Join the `Belema Chemistry Analyzer` AP (password currently hardcoded in
the sketch: `analyzer123` — changing it needs a recompile; HANDOFF's
"changeable, 8+ chars" is Epic B). Recommended client: PowerShell on the
lab PC joined to the AP, which exposes status codes:

```powershell
$r = Invoke-WebRequest -UseBasicParsing "http://192.168.4.1/status"; $r.StatusCode; $r.Headers.'Content-Type'; $r.Content
```

(`curl.exe -i http://192.168.4.1/status` or a phone browser also work for
bodies. Paste **raw** bodies + status codes — screenshots of rendered
JSON are not evidence.)

Code-verified contract today: all four HTTP handlers send **200
unconditionally** (the HANDOFF "202" break was in the unshipped upgraded
zip — S8-2 proves 200 on device). There is **no authentication** on either
transport and **no error signalling**: even a pre-blank `/calculate`
returns 200 with `0.000000`. The BLE command set is *larger* and *not
shape-identical* to HTTP (reduced `/status`/`/assays`, no `blank_set` in
BLE `/calculate`, extra `PATIENT`/`ASSAY`/`MEASURE`/`RUN_PANEL`/
`QC_L1…3`). Python-app expectations (HANDOFF §4): `/status` reachable,
`/setBlank` → 200, `/calculate?wavelength=N` → numeric absorbance.

### S8-0 Session header

Record: flashed commit, client used, SD in/out (drives `sd_card`), blank
state (drives `blank`/`blank_set`), current assay + patient ID on Home.
Baseline `GET /status` paste.

### S8-1 HTTP GET /status

Expected: 200, `application/json`, valid JSON with `device`
("Belema Chemistry Analyzer"), `status` ("ready"), `firmware`
("6.0.0-standalone-4848s040"), `blank`/`sd_card`/`touch` booleans,
`assay` (current assay key), `patient_id`. Checks: (1) change the assay
on the UI → `assay` follows; (2) set a **32-character patient ID** via the
Patient screen (textarea maximum) → body still valid JSON with all eight
fields present and non-null. The handler's JSON doc is 256 B — dropped or
null fields here → `A-02`. Paste both bodies verbatim.

### S8-2 HTTP GET /setBlank

Expect **200** (not 202) with body exactly `{"success":true}`. Side
effects to confirm: `/status` then shows `blank:true`; `/calculate`
returns `blank_set:true`; `calibration.json` on SD (Sweep 4) has fresh
`blankRaw` with `blankSet:true`. Repeat once — idempotent 200.

### S8-3 HTTP GET /calculate

Main probe `?wavelength=515`: post-blank water cuvette → `absorbance
0.000000`; standard cuvette → >0. Fields: `absorbance` (JSON **number**,
6 dp — via ArduinoJson `serialized()`), `wavelength` (echo),
`blank_set`. Edge probes — record echoed `wavelength` + `absorbance` for
each: (no parameter), `=0`, `=abc`, `=99999`, `=-50`. Agent maps the
snap/wrap behaviour (missing→515 default; non-numeric→0; >65535 wraps
uint16; everything snaps to nearest of the 12 firmware wavelengths, S6-1
map governs the physical channel). If `blank_set:false` (no blank loaded
from SD): expect still-200 with `0.000000` and no error field → contract
note `A-03` — any consumer must check `blank_set` itself; this goes in
the Python-app verdict explicitly.

### S8-4 HTTP GET /assays

Expect 200, **28 entries**, each with `key`, `name`, `unit`, `range`,
`type`, `calibrated`. Paste the full body and the count
(`(Invoke-RestMethod "http://192.168.4.1/assays").assays.Count`). Agent
diffs keys/order/range-strings/types against `ASSAYS[]` in the sketch and
`calibrated` flags against `calibration.json`. The handler builds this in
a 2048 B JSON doc — truncated array, missing last entry (`co2_end`), or
null fields → `A-01`.

### S8-5 BLE command set (if a central is available — else record "skipped: no central")

Nordic UART: service `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`, RX `…0002`
(write), TX `…0003` (notify) — nRF Connect or the owner app works. Note
the negotiated MTU if shown. Send each ASCII string exactly; paste raw
replies:

- `GET /status` → reduced shape `{status, blank, assay, patient}` (no
  device/firmware/sd_card/touch; `patient`, not `patient_id`).
- `GET /calculate?wavelength=515` → `{absorbance, wavelength}` only (no
  `blank_set`).
- `GET /setBlank` → `{"success":true,"blank":true}` (differs from HTTP).
- `GET /assays` → `{key,name}` ×28 in **one** notify — far longer than a
  single MTU payload; paste exactly what arrives (length + JSON validity)
  → truncation is `A-04` evidence.
- `PATIENT TEST-001` → `{patient}` ack; verify HTTP `/status` and the
  Home label follow. Then `PATIENT ` + 40 chars → re-check HTTP `/status`
  validity (BLE input unbounded vs the 256 B doc; `A-02` amplifier);
  reset to a short ID afterwards.
- `ASSAY urea` → `{assay}`; `ASSAY bogus` →
  `{"error":"unknown assay"}` (with the default below, the only
  error-shaped replies in either transport).
- `MEASURE` with assay=Urea (endpoint) → `{assay, result, unit, status}`;
  verify a `measurements.csv` row (Sweep 4). Kinetic-assay `MEASURE` only
  optionally and last: the reply can block ~120 s inside the BLE callback
  (cross-ref S7-3).
- `RUN_PANEL` → `{panel_items}` count for the panel selected on the Panel
  screen (empty panel → 0); `QC_L1` → `{"qc":"done"}` (runs a real QC
  check on the current assay — water cuvette).
- `FOO` → `{"error":"unknown command"}`.

Any shape mismatch that would break a consumer written against the HTTP
contract → `A-04`.

### S8-6 Negative/robustness probes

- `GET /unknown` → expect 404 plain text (no `onNotFound` handler).
- `POST /status` → expect 404 (handlers registered GET-only).
- `GET /calculate?wavelength=515` issued **during** an AST kinetic →
  record the client timeout in seconds (expected today — the main
  `loop()` is not serviced during a kinetic wait; LVGL/touch keep running
  via the `waitForMs()` pump; evidence for Epic C, a fail only if the
  device resets,
  cross-ref S7-3 `H-03`).
- Finish with a healthy `GET /status`; AP still advertising.

**Close-out:** Agent diffs every pasted payload against the code contract
above and states the Python-app verdict per HANDOFF §4 expectation
(PASS/FAIL + field-level notes). Defects: `A-01` `/assays` truncation,
`A-02` `/status` doc overflow (long patient ID), `A-03`
silent-zero/no-error-signalling, `A-04` BLE↔HTTP shape or MTU-truncation
mismatch, `A-05` routing surprises (status/method handling). Sweep 8
passes when on-device payloads match the documented contract — or every
mismatch is logged with its consumer impact.

## Sweep 9 — Calibration/QC integrity rules (HANDOFF §6c)

**Status: [NOT RUN — deferred to device, see `docs/DEVICE-TODO.md` D-S9].**

HANDOFF §6c confirmed rules under test: (1) Wi-Fi password changeable,
stored, 8+ chars (default kept); (2) AST/ALT colorimetric stay **blocked**
until owner-created lookup tables + reference range exist on device;
(3) standards auto-store after a successful run and are reused; a repeat
replaces the stored value, **a failed one does not**; show the calibration
date; (4) reagent wavelength >15 nm from the nearest AS7343 channel →
test blocked until approved, approval recorded with date/wavelength/
channel (proposed: wavelength change clears approval + stored standard).

Code audit (2026-12-24): auto-store ✓ and replace ✓ are implemented;
failed-guard ✗ (`performStandardCalibration()` saves unconditionally, no
validity check on the reading); dates ✗ (no date field anywhere in
`calibration.json` or `qc.json`, and no wall clock — no RTC fitted);
wavelength edit/approval ✗ (`ASSAYS[]` wavelengths are compile-time
constants, zero writes in firmware); uncalibrated results still compute
from table defaults with no calibration-state marking on the Result
screen. Bench role here is demonstration + evidence; **every probe is
reversible** — S9-0 backs both JSON files up to the PC first and S9-9
restores them. Water/standards only. "Failed" is defined for this sweep
as: **F1** = Standard tapped with no blank set (absorbance reads 0.0);
**F2** = Standard read on an empty holder with blank set (near-zero but
>0 absorbance). Owner may add F3 (interrupted kinetic standard) if wished.

### S9-0 Backup + baseline (first; power off for file operations)

Power off → SD card to PC → copy `calibration.json` and `qc.json` into a
PC folder `s9-backup-<date>/`. Paste both files (excerpts acceptable if
each shows: one full assay object e.g. `urea`, `blankSet`, `blankRaw`
length — for QC the `sodium` L1 object). Confirm the calibration paste
shows **28 assay objects** + `blankRaw[18]` (the save doc is 2048 B —
missing tail assays would be noted at close-out). Paste `/assays`
`calibrated` flags as baseline; photograph the Cal screen as found.

### S9-1 Successful standard auto-stores and is reused (expected PASS)

Urea: Blank → Standard → file excerpt after (expect `stdAbs>0`,
`stdConc 7.14`, `calibrated:true`; Agent compares with Sweep 5 numbers).
Sample with the same standard as sample: recovery ≈7.14 proves the
*stored* values are reused. Reboot: still calibrated (Sweep 4
persistence). Evidence: before/after excerpts + result value/photo.

### S9-2 Repeat replaces (expected PASS on replace; no audit trail)

Tap Standard with a 50%-diluted developed standard: file `stdAbs` should
≈halve (Agent verifies). Full-strength standard as Sample then reads
≈2× `stdConc` (Agent computes). No confirmation prompt and no history or
date in the file — replace-without-audit-trail noted (feeds `K-01`).
Re-run the proper S9-1 standard afterwards to restore sane calibration
before S9-3.

### S9-3 Failed standard destroys the stored calibration (expected FAIL → K-02)

**F1:** power off, rename `calibration.json` on the PC, reboot (confirm
`/status` → `blank:false`), seat the urea standard cuvette, tap
**Standard before Blank**. Then Blank (water), then Sample. Expected per
code: file now holds urea `stdAbs=0.0` with `calibrated:true` (paste
it); the Sample result silently falls back to table defaults (3.3/7.14 —
Agent proves this from the recovery maths vs S9-1), while the Cal screen
still announces "Standard calibrated". The prior good calibration is
gone from the device until S9-9 restore — that *is* the defect
demonstration (HANDOFF: a failed repeat must not replace).
**F2 (optional):** with blank set, tap Standard with an empty holder →
small-but->0 `stdAbs` gets *used* (no fallback) → Sample wildly wrong
(Agent computes). Photograph screen text at each step.

### S9-4 Calibration/QC dates — absent (expected FAIL → K-01)

Evidence is already in hand from S9-0/S9-3 pastes: neither schema has any
date field (calibration per-assay objects carry only the six numeric/
boolean fields; QC targets/entries likewise, entry `ts` = `millis()`
uptime that restarts at each boot — visible across the S9-3 reboots).
Photograph the Cal screen: no date or per-assay state, only generic
labels. With no RTC fitted (D-H1) the device cannot date anything even
if the schema grew a field — expiry enforcement is impossible today.
Defect `K-01` (calibration date + QC dates; Epic B), never a pass.

### S9-5 Defaults are not calibrations — but results don't say so (expected FAIL → K-03)

With `calibration.json` renamed away and rebooted: paste `/assays`
(expect `calibrated:false` ×28), photograph the Cal screen, run Urea
Sample (standard as sample): a numeric result still appears, computed
from table defaults (Agent verifies the maths ≈7.14-path). Photograph
the Result screen: no "not calibrated"/"defaults" marking (status text
is range-only). Note the asymmetry: the API exposes `calibrated:false`
but UI users cannot tell. Defect `K-03` (UI side). Restore the file
(power off) afterwards.

### S9-6 Wavelength editing + >15 nm approval — absent (expected FAIL → K-04)

Evidence: Cal screen photo (no wavelength displayed or editable anywhere;
firmware audit: zero writes to `ASSAYS[].wavelength`); `/calculate`
accepts arbitrary wavelengths and snaps silently with no approval
concept (S8-3 evidence). Agent-computed distances from `ASSAYS[]`
(physical centres per Adafruit AS7343 enum; last column **conditional**
on Sweep 6 confirming the `R-01` predicted map; this table reflects the
pre-2026-12-25 firmware before `WAVELENGTH_RAW_INDEX` — with the code map,
nominal 405→F1, 425→F2, 450→FZ, 475→F3, 515→F4, 550→F5, 555→FY, 600→FXL,
640→F6, 690→F7, 745→F8, 855→NIR, leaving only sodium 415 nm at 10 nm and
all other assays at 0 nm nominal distance):

| Assay group | Nominal WL | Nominal nearest distance | If R-01 confirmed: physical channel read | Physical distance |
| --- | --- | --- | --- | --- |
| alp/ggt/amylase/co2 | 405 | 0 nm | FZ 450 | 45 nm |
| sodium | 415 | 10 nm | FZ 450 | 35 nm |
| potassium | 425 | 0 nm | FY 555 | 130 nm |
| chloride | 450 | 0 nm | FXL 600 | 150 nm |
| bicarbonate/urea | 475 | 0 nm | NIR 855 | 380 nm |
| calcium/creatinine/co2_end | 515 | 0 nm | Clear (broadband) | n/a |
| magnesium/phosphate/uric/lipase/dbili/tprotein | 550 | 0 nm | Clear (broadband) | n/a |
| ast_color/alt_color | 555 | 0 nm | F2 425 | 130 nm |
| tc/hdl/tg/tbili/haemoglobin | 600 | 0 nm | F3 475 | 125 nm |
| albumin | 640 | 0 nm | F4 515 | 125 nm |
| ast/alt | 690 | 0 nm | F6 640 | 50 nm |

Reading: under the firmware's nominal belief every assay is ≤10 nm (no
approvals needed); if S6-1 confirms the physical map, **every** assay
exceeds 15 nm or reads broadband Clear — the approval workflow (Epic B)
then becomes mandatory alongside the `R-01` fix. Defect `K-04`.

### S9-7 AST/ALT colorimetric blocked-until-owner-tables rule (owner verdict)

Run AST (Color) Sample with water (standard if stocked) and photograph
the Result screen. Expected per code: a numeric result from the built-in
`AST_TABLE` with code range "Up to 12" — i.e. **not blocked**. §6c says
the test stays blocked until owner-created tables + range exist.
**Owner to confirm:** are the in-code tables yours/approved? If yes,
record the rule as satisfied by stored tables; if no, defect `K-05`
(placeholder tables currently drive results).

### S9-8 QC integrity observations

Paste the `qc.json` sodium object (targets/`set` flags/`data`; confirm
no set-date). After S9-2's recalibration, photograph the QC screen and
paste the same `qc.json` excerpt: recalibration neither clears nor flags
QC history (code-confirmed — separate files, no coupling). Owner decision
for Epic B design: should recalibration force a QC rerun before results
are trusted, and should QC targets carry dates? Record the decision;
`K-06` only if the owner confirms a rule that is absent today.
(Westgard behaviour itself is Sweep 5/S5-6.)

### S9-9 Restore + verify (mandatory close)

Power off → restore both files from `s9-backup-<date>/` → reboot → paste
`/assays` flags and file excerpts matching the S9-0 baseline; confirm a
normal Urea Sample behaves as in S9-1. Sweep 9 is not complete until the
device is back to its pre-S9 calibration state.

**Close-out rule table** (Agent completes; pass = on-device verdict per
rule, gaps logged — never pass by default):

| HANDOFF §6c rule | Verdict evidence | Defect if unmet |
| --- | --- | --- |
| Wi-Fi changeable + stored, 8+ chars, default kept | S8-6/S9-6 photos: no settings UI; password hardcoded | `K-07` → Epic B |
| AST/ALT colorimetric blocked until owner tables | S9-7 + owner provenance verdict | `K-05` |
| Standard auto-store + reuse | S9-1 file + recovery | — |
| Successful repeat replaces | S9-2 file diff | — (audit trail → `K-01`) |
| Failed standard keeps old value | S9-3 F1/F2 file excerpts | `K-02` |
| Show calibration date | S9-4 schema + photos | `K-01` (cal + QC dates) |
| >15 nm wavelength blocked + approval recorded | S9-6 table + photos | `K-04` |

## After the sweeps — gated epics (not started until Sweeps 1–5 pass)

- **Epic A — API/registry/calculations refactor (HANDOFF Phases 2–3):**
  extract pure calculation functions + one assay registry; PC unit tests
  against Python-app expected outputs (owner supplies sample input/output
  vectors per assay: creatinine ratio, CO₂, bilirubin 185/246, AST/ALT lookup
  ×10, HDL, derived LDL/eGFR/anion gap/…, unit conversions).
- **Epic B — Storage v2 + RTC + settings:** versioned calibration/QC/log
  files with dates, DS3231 clock on the sensor I²C bus (SDA 2/SCL 1),
  editable wavelength + >15 nm approval (S9-3/S9-4), stored standards with
  calibration date, changeable Wi‑Fi password (8+ chars).
- **Epic C — Non-blocking job engine:** replace the kinetic `waitForMs()`
  waits with a timed state machine + progress UI/cancel (HANDOFF layer 2).
  The live analysis overlay with countdown and scatter chart is already
  implemented; state machine/cancel remain open.
- **Epic D — Suction/sipper:** *owner decision gate first* (sipper-only
  recommended vs. auto dispensing/mixing); then pump sizing, flow cell,
  volume/carryover tests (HANDOFF Phase 4a).
- **Epic E — Full-assay UI:** remaining assay flows, Levey–Jennings chart,
  SD/touch/calibration status cues.
- **Epic F — Method comparison:** against a reference analyser; gate for any
  patient use (HANDOFF Phase 6).

## Master tracker

| Sweep | Tasks | Status |
| --- | --- | --- |
| 0 Baseline/hygiene | S0-1…S0-3 | ◐ agent side done 2026-12-24 (S0-2 verified); lab S0-1/S0-3 pending |
| 1 Compile/upload/boot | S1-1…S1-3 | ◐ deferred to device (`DEVICE-TODO.md` D-S1-1…D-S1-3); runbook ready |
| 2 Visual pass | S2-1…S2-3 | ◐ checklist prepared 2026-12-24; photos deferred to device (D-S2) |
| 3 Touch/keyboards | S3-1…S3-6 | ◐ script prepared 2026-12-24; deferred to device (D-S3) |
| 4 SD/persistence | S4-1…S4-5 | ◐ script prepared 2026-12-24; deferred to device (D-S4) |
| 5 Workflow smoke | S5-0…S5-7 | ◐ script prepared 2026-12-24; deferred to device (D-S5) |
| 6 Sensor bench | S6-0…S6-5 | ◐ script prepared 2026-12-24; deferred to device (D-S6) |
| 7 Heap/stability | S7-0…S7-5 | ◐ script prepared 2026-12-24; deferred to device (D-S7) |
| 8 API compatibility | S8-0…S8-6 | ◐ script prepared 2026-12-24; deferred to device (D-S8) |
| 9 Calibration rules | S9-1…S9-4 | ☐ |
| Epics A–F | gated, see above | ☐ |

**Start here:** Sweep 0 + Sweep 1 in the first bench session (~30–45 min).
Bring back the boot log and compile tail; Agent updates `STATUS.md` with the
verdicts before moving to Sweep 2.
