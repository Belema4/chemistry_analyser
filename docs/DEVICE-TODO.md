# Device TODO — work only the lab PC / ESP32 can do

_Last updated: 2026-12-24. Companion to `docs/SWEEP.md` (the plan) and
`docs/STATUS.md` (the evidence log)._

## Why this file exists

The cloud agent can edit this repository, review code, compute statistics
from returned data, and prepare scripts/checklists — but it **cannot**
access the lab Windows PC, the Arduino IDE, the CH340 COM port, the ESP32
panel (camera/display/touch), microSD card, cuvettes/standards, or any
attached hardware. Everything in that category is parked here so it is
never silently dropped: work proceeds on paper/code now, and each item
below is executed later on the device, in sweep order.

Owners: **Owner** = human at the lab PC / bench. **Agent** = cloud agent
(reviews returned evidence, updates `docs/STATUS.md`, ticks `docs/SWEEP.md`).

Return format for every item: paste the text evidence (compile tails, boot
logs, HTTP responses, file excerpts) or attach photos with the file names
given in `docs/SWEEP.md`. One item at a time is fine — partial evidence is
useful; Agent records verdicts in `docs/STATUS.md` and ticks the tracker.

## Blocked-on-device items, in execution order

| ID | Sweep task | Exact action (detail in `docs/SWEEP.md`) | Evidence to return | Blocks |
| --- | --- | --- | --- | --- |
| D-S0-1 | S0-1 lab sync | In the lab repo folder (`…\projects\chemistry_analyser\chemistry_test\`): `git pull origin main`, confirm `git log --oneline -1` shows `1cad5e7` (or newer `main`); stop opening the old `chemistry_analyser.ino` | `git log --oneline -1` output | Everything (proves the right sketch is being built) |
| D-S0-3 | S0-3 IDE Tools | Open only `chemistry_test.ino`; tick every row of the S0-3 mapping table. Critical: USB Mode = USB-OTG (TinyUSB), CDC On Boot = Disabled, Partition = 8M with spiffs (3MB APP), Flash = 16MB, PSRAM = OPI | Tools-menu screenshot(s), or “tick-list done” + any option you could not find | S1 (wrong USB mode breaks touch) |
| D-S1-1 | S1-1 compile | PowerShell block in SWEEP §Sweep 1: `arduino-cli compile --fqbn <AGENTS FQBN> --build-path build .` | Compile tail incl. `Sketch uses …` and `Global variables use …` lines (CI already green on this exact tree 2026-12-25 — runs 51798461412 + main 51799113383: 1,730,627 B (51%), globals 204,552 B (62%); the lab compile in the upload command should match, keep its tail as the S1-1 evidence) | S1-2, S1-3 |
| D-S1-2 | S1-2 upload | Same block, second command with `--upload -p COM4` (Serial Monitor closed, one build at a time) | Upload tail incl. `Hash of data verified.` | S1-3 |
| D-S1-3 | S1-3 boot trace | Serial0/COM4 @115200 open **before** pressing RST; capture reset → `[BOOT] BLE up - READY`, observe 10 s, tap one tile (`[TOUCH] PRESS …`). Then live-graph spot-checks (new in this build): (a) Cal screen → “Live graph” switch ON → endpoint Sample shows the labelled ~10 s Analysis graph (assay + wavelength header, axis captions, live `A = …` readout) then the Result; (b) switch OFF → endpoint Sample returns instantly, no overlay; (c) reboot → switch state persisted and the Home status line shows matching `Graph: ON/OFF` | Full boot-log text + one line per graph check (a/b/c) stating the observed switch state and whether the graph appeared | Sweeps 2–5 (nothing visual can be judged on an unproven boot) |
| D-S2 | Sweep 2 photos | Straight-on photos per SWEEP §Sweep 2: 9 screens + Patient/QC keyboards shown (`S2-<screen>.jpg`); Result/Panel Report may be marked “deferred to S5” for their first content photos | Photo set + defect IDs you noticed (`V-xx`) | Code fixes for layout; Sweep 3 can still run |
| D-S3 | Sweep 3 touch/input | Full script in SWEEP §Sweep 3 (S3-1 nine-point coordinate sweep, S3-2 navigation matrix, S3-3 patient keyboard save/cancel/READY steps, S3-4 QC binding + empty/huge-input probes, S3-5 list scrolling, S3-6 Sample→Result→Done on Sodium) | Coordinate table + serial `PRESS` excerpts + per-step outcomes, defects as `T-xx` | Sweep 5 workflow confidence |
| D-S4 | Sweep 4 SD | Full script in SWEEP §Sweep 4: FAT32 card (powered off to insert) → `SD.begin=1`; six ordered writes (first-boot headers only, Blank→`calibration.json`, Sodium Standard, Sample row, QC Set/Run, Panel rows); reboot persistence table; no-card boot; probes: no-card silent writes, corrupt-JSON recovery (backup card first), >2 KB log seek, comma in patient ID | Boot excerpts with/without card + card listings at each stage + **full text of all 4 files** + defects (`C-xx`) | Calibration/QC persistence claims |
| D-S5 | Sweep 5 workflows | Full script in SWEEP §Sweep 5, sessions A (Urea + AST + Creatinine-177 with pre-standard probes and stopwatch timings), B (CO2 ratio, endpoint-only Panel, Sodium QC/Westgard incl. no-target and repeat-run probes), C+ (28-assay matrix, endpoints then kinetics). Water/standards only — no patient samples | Session header (lots/expiry), timed results/photos per run, `calibration.json`/`qc.json`/`measurements.csv`/`reports.csv` excerpts, defects `W-xx`/`Q-xx` (Agent computes recoveries/z-scores) | Sweep 6 baselines; any assay-table trust |
| D-S6 | Sweep 6 sensor bench | Full script in SWEEP §Sweep 6: S6-0 pipeline sanity (pre-blank guard, timing, blankRaw headroom), S6-1 12-wavelength channel map per coloured standard (code now maps `WAVELENGTH_RAW_INDEX[12]` to SMUX raw order: 515→raw[8] F4 etc.; confirm the physical map on the bench), S6-2 dilution linearity, S6-3 10× repeatability incl. reseating, S6-4 15-min drift, S6-5 ambient probe. Browser/API readings only, water/developed standards | Session header (lamp/cuvette), `/status` JSON, `blankRaw[18]`, 12-value tables per cuvette, dilution/repeatability/drift series (Agent computes mean/SD/CV + verdicts each channel; defects `R-01…R-07`) | Epic A assay registry; bench confirmation of the code channel-map fix; any assay-table trust |
| D-S7 | Sweep 7 heap | Full script in SWEEP §Sweep 7 — **starts D-S7-0: compile/upload the Agent-supplied S7-0 logging patch** (`LV_USE_MEM_MONITOR=1`, RTC boot counter, 10 s `[HEAP]` Serial0 line; code fully spec'd in SWEEP, own commit on request), then S7-1 baseline states, S7-2 15-min UI-cycling soak, S7-3 assay-run soak (AST/creatinine kinetics watch for watchdog resets during the 30–120 s kinetic waits), S7-4 API load (100× `/calculate` etc.), S7-5 60-min idle. Serial0 logged to file throughout | New compile sizes + `[BOOT] count=`/first `[HEAP]` lines (S7-0), then per-phase `[HEAP]`/`[BOOT]` log excerpts/full log (Agent computes drain rates, fragmentation, reset count; defects `H-01…H-05`) | Epic C priority; any “add more UI” work |
| D-S8 | Sweep 8 API | Full script in SWEEP §Sweep 8: HTTP `/status` (+32-char patient-ID edge vs 256 B doc), `/setBlank` (200-not-202 proof), `/calculate` (+no-param/`abc`/`99999`/`-50` edges, pre-blank silent-zero), `/assays` (28-entry completeness vs 2048 B doc), BLE command set over Nordic UART `…0001/0002/0003` (`GET …`, `PATIENT`, `ASSAY`, `MEASURE`, `RUN_PANEL`, `QC_L1…3` — reduced shapes + single-notify MTU truncation risk), negative probes (404s, request-during-kinetic timeout). PowerShell snippets in SWEEP; bench AP only — no auth on either transport | Raw bodies + status codes per probe, `/assays` count, BLE replies + negotiated MTU, timeout seconds (Agent diffs vs code contract + HANDOFF §4 Python expectations; defects `A-01…A-05`) | HANDOFF Phase 2 sign-off |
| D-S9 | Sweep 9 calibration rules | Full script in SWEEP §Sweep 9: S9-0 back up `calibration.json`+`qc.json` to PC **first**; S9-1 auto-store/reuse, S9-2 repeat-replaces (50% dilution), S9-3 failed-standard demos F1 (no-blank → now rejected: `NO BLANK`, calibration unchanged) and optional F2 (empty holder), S9-4 date-absence evidence, S9-5 uncalibrated ratio result + Result-screen marking check (now `NO STANDARD`/`--`, nothing logged) and endpoint defaults, S9-6 wavelength/approval absence (+Agent distance table), S9-7 AST(Color) blocked-rule check (**owner confirms table provenance**), S9-8 QC-after-recalibration observation (**owner decision** for Epic B), S9-9 restore backups + verify baseline. Power off for all file swaps; water/standards only | Backup confirmation, before/after file excerpts per probe, `/assays` flags, Cal/Result/QC screen photos, restored-state excerpts (Agent completes §6c rule table; defects `K-01…K-07`) | Epic B storage design; any patient use |

## Physical / procurement items (cannot be done from the cloud at all)

| ID | Item | Notes |
| --- | --- | --- |
| D-H1 | DS3231 RTC module + coin cell | Epic B hardware; shares sensor I²C (SDA 2/SCL 1). Buy/wire on the bench, then Agent adds firmware. |
| D-H2 | Suction/sipper hardware | **Owner decision gate first** (sipper-only vs. dispensing+mixing, HANDOFF §6b/§6d): flow cell, pump + I²C motor driver, waste bottle, separate motor power. No firmware until the design is chosen. |
| D-H3 | Reference-analyser access for method comparison | Epic F gate before any patient use; needs standards/samples protocol agreed with the owner/lab. |

## Explicitly not blocked (Agent continues these meanwhile)

- Sweep planning, checklists, and code review against `AGENTS.md` invariants.
- Code changes for defects found by *reading* the current source (each as its
  own focused commit + `docs/STATUS.md` update, marked **[UNVERIFIED]** until
  a DEVICE-TODO item re-tests it on hardware).
- Statistics (Sweep 6 CVs, recovery %) computed from Owner-returned readings.
- GitHub hygiene: PRs, closing superseded PRs, keeping this file's tracker
  and `docs/SWEEP.md` in sync.

## Close-out rule

An item leaves this file only when its evidence is pasted/attached, Agent
records the verdict in `docs/STATUS.md`, and the matching row in
`docs/SWEEP.md`'s master tracker is ticked. Until then it stays listed here
as **[UNVERIFIED]** on the device — plan progress does not imply bench proof.
