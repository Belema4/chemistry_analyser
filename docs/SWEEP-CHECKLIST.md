# Sweep checklist (summary)

One-line view of the sweeps in [`SWEEP.md`](SWEEP.md). Each item must return
evidence as specified in [`DEVICE-TODO.md`](DEVICE-TODO.md). Full command
blocks and pass criteria are in `SWEEP.md`.

| Sweep | Task | Expected outcome |
| --- | --- | --- |
| S0 | `git pull origin main`, confirm `git log --oneline -1` matches the lab repo | Local `main` matches `origin/main` |
| S1-1 | `arduino-cli compile` with the AGENTS FQBN | Pass: `Sketch uses …` / `Global variables use …` lines |
| S1-2 | Same command with `--upload -p COM4` | Upload tail incl. `Hash of data verified.` |
| S1-3 | Capture Serial0 (COM4, 115200) boot trace from reset | Full boot log incl. `[BOOT] BLE up - READY`; no watchdog loop |
| S2 | Visual pass: 9 screens + Patient/QC keyboards on the 480×480 panel | Per-screen photos; defect IDs (`V-xx`) |
| S3-1 | Nine-point coordinate sweep | Coordinate table; all points map to intended widgets |
| S3-2 | Navigation matrix (tiles, lists, back buttons) | Expected navigation per screen |
| S3-3 | Patient keyboard save/cancel/READY | Save stores ID; Cancel discards; READY returns home |
| S3-4 | QC binding + empty/huge-input probes | Target/SD bind; max length 10 enforced |
| S3-5 | List scrolling (assay, panel, QC, log, report) | Scroll works; no overlap with header/back |
| S3-6 | Sample → Result → Done on Sodium | Result shows value/unit/range/status; Done returns home |
| S4 | SD card: insert FAT32; six ordered writes (first-boot headers, Blank→`calibration.json`, Sodium Standard, Sample row, QC Set/Run, Panel rows); reboot persistence; no-card boot; corrupt-JSON recovery; >2 KB log seek; comma in patient ID | `SD.begin=1` with card; files persist across reboot; no-card values gone; log seek correct |
| S5 | Workflow smoke tests (bench standards/water only) | Sessions A (Urea + AST + Creatinine-177), B (CO2 ratio, endpoint-only Panel, Sodium QC/Westgard), C+ (28-assay matrix) produce expected values/statuses |
| S6-0 | Pipeline sanity: pre-blank guard, timing, `blankRaw[18]` headroom | Expected pass |
| S6-1 | 12-wavelength channel map per coloured standard | Every assay reads its predicted photodiode; mismatch = defect `R-01`–`R-07` |
| S6-2 | Saturation / Beer-Lambert linearity | Expected slope/linearity |
| S6-3 | Repeatability (10×) | Mean/SD/CV per channel |
| S6-4 | Drift (15 min) | Expected drift verdict |
| S6-5 | Ambient-leak probe (optional) | Only if holder admits room light |
| S7-0 | Heap-logging build patch (`LV_USE_MEM_MONITOR=1`, RTC boot counter, 10 s `[HEAP]` Serial0 line) then upload | New compile sizes; `[BOOT] count=`/first `[HEAP]` lines |
| S7-1 | Baseline heap states | Baseline drain rate recorded |
| S7-2 | UI-cycling soak (~15 min) | No reset/loss |
| S7-3 | Assay-run soak (AST/creatinine kinetics) | No watchdog reset during the 30–120 s kinetic waits |
| S7-4 | API/storage load (100× `/calculate` etc.) | No reset; heap drain recorded |
| S7-5 | Idle endurance (60 min) | Stable |
| S8-1 | HTTP `GET /status` (+32-char patient-ID edge) | JSON per code contract |
| S8-2 | HTTP `GET /setBlank` | **200 with success/status field** (202 `confirm_on_device` is the known break) |
| S8-3 | HTTP `GET /calculate` (no param / `abc` / `99999` / `-50`, pre-blank silent-zero) | Correct JSON per contract |
| S8-4 | HTTP `GET /assays` | 28-entry completeness vs 2048 B doc |
| S8-5 | BLE command set (GET…, `PATIENT`, `ASSAY`, `MEASURE`, `RUN_PANEL`, `QC_L1..L3`) | Replies as specified; MTU truncation risk noted |
| S8-6 | Negative/robustness probes (404s, request-during-kinetic timeout) | Expected statuses/timeouts |
| S9-1 | Successful standard auto-stores and is reused | **Expected PASS** |
| S9-2 | Repeat replaces (50% dilution) | **Expected PASS on replace; no audit trail** |
| S9-3 | Failed standard destroys the stored calibration | **Expected FAIL (K-02)** |
| S9-4 | Calibration/QC dates absent | **Expected FAIL (K-01)** |
| S9-5 | Defaults are not calibrations; results don't say so | **Expected FAIL (K-03)** |
| S9-6 | Wavelength editing + >15 nm approval absent | **Expected FAIL (K-04)** |
| S9-7 | AST/ALT colorimetric blocked-until-owner-tables rule | Owner provenance verdict (K-05 if unmet) |
| S9-8 | QC integrity observations | Observed; defects `K-xx` if any |
| S9-9 | Restore backups + verify baseline | Restored state matches baseline |

## After the sweeps
Gated epics (not started until Sweeps 1–5 pass): full assay set UI, DS3231 RTC, suction design (owner decision), method comparison before any patient use.
