# UI reference — LVGL v9 theme and screens

The UI is a single-file LVGL v9.6 implementation in `chemistry_test.ino`
(sections 8–11). All screens are created once in `setup()` and kept resident; navigation
is `showScreen(scr_*)` → `lv_screen_load()`.

## Canvas and tokens

- Resolution: **480 × 480**, RGB565. Side margin generally **14–16 px**.
- Fonts enabled in `lv_conf.h`: Montserrat **12, 14, 16, 18, 20, 24, 28, 32**
  (default 16). Do not use other sizes or symbol glyphs without enabling them.
- Palette (`COL_*` macros, section 9):

| Token | Hex | Use |
| --- | --- | --- |
| `COL_BG` | `#0B1220` | Screen background |
| `COL_SURFACE` | `#121C2E` | Header, cards, list rows, keyboard body |
| `COL_SURFACE2` | `#1B2940` | Secondary buttons, pills, keyboard keys |
| `COL_BORDER` | `#26364F` | 1 px card/list/keyboard borders |
| `COL_TEXT` | `#F1F5F9` | Primary text |
| `COL_MUTED` | `#94A3B8` | Hints, captions, units, data lines |
| `COL_PRIMARY` | `#14B8A6` | Teal accent, primary buttons, focus, header bar |
| `COL_ON_PRIMARY` | `#052E2B` | Dark text on primary buttons |
| `COL_ACCENT` | `#38BDF8` | Subtitle, assay name in result, secondary highlights |
| `COL_PURPLE` | `#8B5CF6` | Panel tile / Run Panel |
| `COL_AMBER` | `#F59E0B` | LOW status, panel highlights, warnings |
| `COL_OK` | `#22C55E` | NORMAL status, success labels |
| `COL_ERR` | `#EF4444` | HIGH status / reject / errors |
| `COL_BLUE` | `#3B82F6` | Reserved accent |
| `COL_CARD_PRESS` | `#24364F` | Pressed card/tile background |

- LVGL theme: `LV_THEME_DEFAULT_DARK 1`. Widgets also carry explicit styles so they look
  consistent regardless of the theme.
- `lv_conf.h` memory: `LV_MEM_SIZE = (128 * 1024U)`, `LV_USE_KEYBOARD 1`.
  Static globals leave ~123 KB heap; Wi-Fi + BLE + LVGL share it. Use `lv_mem_monitor()`
  before adding images or many new objects.

## Helper catalogue (section 9)

| Helper | Purpose |
| --- | --- |
| `showScreen(scr)` | `lv_screen_load(scr)`. |
| `styleScreen(scr)` | Background `COL_BG`, no padding/border, scrolling off. Call for every screen. |
| `makeHeader(scr, title, subtitle)` | 480×60 top bar (`COL_SURFACE`), title 18 px, teal subtitle 12 px, 3 px teal bottom bar. Subtitle may be `nullptr` for a centered title. |
| `makeCard(parent, w, h, align, x, y)` | Rounded (16 px) surface card with 1 px border, 14 px padding, soft shadow, scrolling off. |
| `makeBtnColored(parent, text, cb, w, h, align, x, y, bg, fg, font, radius)` | Generic button leaf. Pressed darkens bg by 22 and removes shadow. |
| `makeBtn(...)` | Primary teal button, 16 px font, radius 14. |
| `makeGhostBtn(...)` | `COL_SURFACE2` secondary button, `COL_TEXT` text, radius 14. |
| `makeTile(parent, title, subtitle, accent, cb, x, y)` | 144×64 home tile at absolute top-left `(x, y)`: left 5 px accent strip, title 16 px, subtitle 12 px in accent, clipped corners. |
| `makePillLabel(parent, w, h, y)` | Rounded status pill at top-center, `COL_SURFACE2` bg, teal 14 px text, `LONG_DOT`. |
| `styleTextarea(ta)` | Dark input: `COL_SURFACE`, 1 px border turning teal 2 px when focused, radius 12, 16 px font, teal cursor, muted placeholder. |
| `makeList(parent, w, h, x, y)` | Transparent scrollable `lv_list`, centered at offset `(x, y)`, 6 px row gap, teal scrollbar. |
| `clearList(list)` | `lv_obj_clean(list)` before rebuilding rows. |
| `addListRow(list, text, cb, user_data)` | 46 px bordered row; pressed state teal border; passes `user_data` to `cb`. |
| `addListText(list, text)` | 28 px muted 12 px non-clickable caption row. |
| `addListLine(list, text)` | 36 px card-like non-clickable data row for logs. |
| `styleKeyboard(kb, mode)` | 464×224 dark keyboard at bottom-center (`y=-6`), `COL_SURFACE2` keys, 5 px gaps, teal pressed/checked keys, hidden initially. |
| `showKeyboard(kb, ta)` | Unhides, brings to foreground, binds textarea. |
| `hideKeyboard(kb)` | Unbinds textarea and hides. |
| `addBackButton(scr, cb)` | Full-width 452×48 ghost "Back" button at bottom (`y=-12`). |
| `setResultBadge(lbl, status)` | Colors badge: `HIGH`, and any `NO ...` status (`NO SENSOR`, `NO BLANK`, `NO STANDARD`) → `COL_ERR`; `LOW` → `COL_AMBER`; else `COL_OK`; dark text. |

### Conventions

- Header occupies `y=0..60`. Content areas usually start at `y=68–80` and leave
  `y=420+` for the Back button or keyboard.
- Touch targets should be **≥ 44 px** high. Lists scroll internally; never let them
  overlap the header or the back button.
- Text is ASCII; avoid Unicode symbols unless the enabled Montserrat range covers them.
- Rebuild list contents inside `refresh*` functions using `clearList()` then add rows.
  Never `lv_obj_clean()` a screen that holds persistent widgets (cards/labels) unless
  you recreate those handles.

## Screens (section 11)

| Screen handle | Builder | Header | Controls |
| --- | --- | --- | --- |
| `scr_home` | `buildHomeScreen()` | "Belema Chemistry Analyzer" / "Standalone Analyzer \| v6.0" | Status card (assay 20 px, patient accent 16 px, status line 12 px: `Blank: OK/NO \| Sensor: OK/NO \| SD: OK/NO \| Panel: N`) at `y=68`; six 144×64 tiles at `x=14/168/322`, `y=170/242` (Assay, Patient, Panel, Calib, QC, Log); 2×2 primary action buttons at `x=16/244`, `y=318/388` (Blank, Standard, Sample, Run Panel). |
| `scr_assay` | `buildAssayScreen()` | "Select Assay" / "Tap an assay to make it active" | `assay_list` 452×324 centered; active row highlighted teal; Back button. |
| `scr_patient` | `buildPatientScreen()` | "Patient" / "Enter or review the patient ID" | Card `y=80` with "PATIENT ID" caption and `ta_patient` (one line, max 32 chars); Save + Cancel at `y=236`; hint at `y=316`; hidden `kb_patient` (text lower). |
| `scr_panel` | `buildPanelScreen()` | "Panel Builder" / "Tap assays to add or remove" | `lbl_panel_info` pill at `y=68`; `panel_list` 452×292 centered at `y=18` offset; Back (`refreshHome` then home). |
| `scr_cal` | `buildCalScreen()` | "Calibration" / "Blank and standard workflow" | Card `y=80` with "CALIBRATION STATUS" caption and `lbl_cal_info`; Blank + Standard 218×84 at `y=232` (success text `COL_OK`, failure text `COL_ERR` "Blank FAILED / No sensor signal - not saved" or "Standard FAILED / No valid reading - not saved"); hint at `y=334`; Back (`refreshHome`). |
| `scr_qc` | `buildQCScreen()` | "Quality Control" / "Levey-Jennings / Westgard rules" | `lbl_qc_info` pill `y=68`; `ta_qc_target` (x=14) and `ta_qc_sd` (x=290) at `y=110`; Set L1/L2/L3 144×42 at `y=162`; Run L1/L2/L3 144×46 at `y=212`; `qc_list` 452×138 centered at `y=97`; Back; hidden `kb_qc` (number). |
| `scr_log` | `buildLogScreen()` | "System Log" / "Latest 20 result entries" | `log_list` 452×324 centered; Back. Shows SD missing message if `!sdReady`. |
| `scr_result` | `buildResultScreen()` | "Result" / "Sample measurement" | Card 440×240 at `y=94`: `lbl_result_assay` (20 px accent), `lbl_result_value` (32 px, filled with `String(v, 2)` — never `%f`, see Widget notes), `lbl_result_unit` (16 px muted), `lbl_result_range` (12 px muted), `lbl_result_status` badge bottom; "Done" button 452×52 bottom. Blocked Sample runs show value `--`, empty unit, an instruction line ("AS7343 not detected - check SDA=2 SCL=1 wiring" / "Tap Blank first with water in the cuvette" / "Tap Standard first with the assay standard") and a red `NO SENSOR` / `NO BLANK` / `NO STANDARD` badge; nothing is logged. |
| `scr_report` | `buildReportScreen()` | "Panel Report" / "Latest panel run" | `report_list` 452×324 centered; status-colored rows; Back (`refreshHome`). |
| `scr_analysis` | `buildAnalysisScreen()` | "Analysis" / "Kinetic run in progress" | `lbl_analysis_countdown` (top-center, "Elapsed: N s") + `analysis_chart` scatter (452×180; X axis 0–120 s, Y axis 0–1000 in absorbance×100 units). Points are appended at each kinetic reading (creatinine: 30 s, 120 s; CO₂: 0/60/120 s; other kinetics: 0 s and interval s). Shown during `runKinetic` via `analysisShow()`; previous screen restored via `analysisRestore()`. Because the run executes inside an LVGL event callback, `lv_timer_handler()` is a no-op there (its `already_running` guard); `waitForMs()`, `addAnalysisPoint()` and both screen switches call `lv_refr_now(NULL)` to force each frame onto the panel. |

### Refresh functions

| Function | Updates |
| --- | --- |
| `refreshHome()` | `lbl_home_assay`, `lbl_home_patient`, `lbl_home_status` (`Blank: OK/NO \| Sensor: OK/NO \| SD: OK/NO \| Panel: N` from `blankSet`, `sensorReady`, `sdReady`, `currentPanel.size()`). |
| `refreshAssayList()` | Rebuilds `assay_list`; tap sets `currentAssay`, calls `refreshHome()`, returns home. |
| `refreshPanelList()` | Updates `lbl_panel_info` ("Panel: N assay(s) selected") and rebuilds `panel_list` with remove rows + add rows. |
| `refreshQCScreen()` | Updates `lbl_qc_info` with assay name and per-level counts, then calls `refreshQCList()`. |
| `refreshQCList()` | Rebuilds `qc_list` with newest-first entries (up to last 10 per level): `L<n> value z=±x.xx PASS/FAIL`; failed rows tinted red. |
| `refreshLogList()` | Reads last 2 KB of `/measurements.csv`, shows last 20 lines; SD/not-found messages otherwise. |
| `refreshReportList()` | Rebuilds `report_list` from `lastPanelRun` (patient, panel name, each `assay: value unit [status]`; status colors: NORMAL green, LOW amber, HIGH and any `NO ...` status red; blocked items render `assay: -- [NO ...]`). |

### Workflow gating and failure feedback

- `measureAssay()` checks prerequisites **before** reading or running `runKinetic`:
  `!sensorReady` → status `NO SENSOR`; `!blankSet` → status `NO BLANK`; creatinine/CO2
  without `calibrated && stdDeltaA > 0` → `NO STANDARD`. The Result screen shows `--`
  instead of a misleading `0.00`, `setResultBadge()` colors the badge red, and
  `logResult()` is skipped. Blocked runs return immediately (no 30/120 s wait).
- Home `Blank`/`Standard` callbacks call `refreshHome()`, then replace `lbl_home_status` with
  "Blank FAILED: sensor not detected (check wiring)" / "Blank FAILED: no sensor signal" or
  "Standard FAILED: not saved" if the action failed.
- `performBlank()` returns false (and leaves `blankSet` unchanged) when `!sensorReady`
  (`[BLANK] FAILED: sensor not detected - not saved`) or when all 18 raw channels are 0
  (`[BLANK] FAILED ...`). HTTP `/setBlank` returns `{"success":false}` and BLE
  `GET /setBlank` returns `success:false,blank:<current>` in that case.
- `performStandardCalibration()` returns false without saving when no blank is set, endpoint
  absorbance ≤ 0, or kinetic ΔA ≤ 0 (`[CAL] <key> ... FAILED ... not saved`); a failed repeat
  cannot overwrite a valid calibration.
- QC `Run L1/L2/L3` with a blocked assay shows "Blocked: sensor not detected", "Blocked: tap
  Blank first" or "Blocked: run Standard first" in `lbl_qc_info` (`COL_ERR`) and records no QC
  point.
- `Run Panel` records blocked items with the `NO ...` status and reports them as `--`; no
  blocked kinetic item starts its wait.

## Soft keyboards

- **Patient:** `kb_patient = lv_keyboard_create(scr_patient)` with
  `LV_KEYBOARD_MODE_TEXT_LOWER`, 464×224 at bottom. Opens when `ta_patient` receives
  `LV_EVENT_CLICKED`; `READY` trims and saves `patientId`, calls `refreshHome()` and
  returns home; `CANCEL` hides the keyboard. Save button returns home; Cancel button
  returns home without saving.
- **QC:** `kb_qc = lv_keyboard_create(scr_qc)` with `LV_KEYBOARD_MODE_NUMBER`, same size.
  Opens on click of `ta_qc_target` or `ta_qc_sd`; `READY`/`CANCEL` hide it. Both textareas
  max length 10. Set L1/L2/L3 copy current field text to the selected level target/SD,
  save, refresh, and show a confirmation pill in `COL_OK`.
- The keyboard covers the lower 224 px of the screen; the Patient QC fields sit above
  (`y=110..154`), and QC list/back are visually behind it while open — verify on device.
- Home handlers call `hideKeyboard(kb_*)` before navigating so a keyboard cannot remain
  visible over another screen.

## Widget/API notes (LVGL v9.6)

- Widget creation: `lv_button_create`, `lv_label_create`, `lv_list_create`,
  `lv_textarea_create`, `lv_keyboard_create`, `lv_obj_create`.
- Screen load: `lv_screen_load` (not `lv_scr_load`). Lists: `lv_list_add_button` (no
  `lv_list_add_text`). Flags: `lv_obj_remove_flag` (no `lv_obj_clear_flag`).
- Screen objects created with `lv_obj_create(NULL)` are screens; `styleScreen()`
  removes scrolling and padding.
- Styles use `lv_obj_set_style_*(obj, value, selector)`; selectors `0`, `LV_STATE_*`,
  `LV_PART_*` (e.g. `LV_PART_ITEMS`, `LV_PART_CURSOR`, `LV_PART_SCROLLBAR`).
- `lv_obj_set_style_pad_hor` / `pad_ver` / `pad_row` / `pad_column` exist in v9.6.
- `lv_event_get_user_data(e)` is used for row index callbacks; cast through `intptr_t`.
- `lv_timer_handler()` returns immediately inside an event callback (re-entrancy guard);
  use `lv_refr_now(NULL)` to render from a blocking handler.
- `LV_USE_FLOAT 0` in `lv_conf.h`: LVGL's built-in printf has no float conversion, so
  `lv_label_set_text_fmt(..., "%f", x)` outputs a literal `f`. Use `String(x, 2)` or
  `snprintf` + `lv_label_set_text`.

## Backlog ideas for the UI agent

- Levey-Jennings chart for QC history.
- Persistent status chips (SD/touch/calibration) and clearer disabled states.
- Confirm dialogs for destructive actions (remove from panel, overwrite calibration).
- Visual polish: consistent vertical rhythm, icon-free shape accents, empty states,
  larger tap areas on QC Set buttons (currently 42 px high).
