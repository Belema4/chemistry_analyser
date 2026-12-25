# Hardware reference — Guition ESP32-4848S040C (XH-S3E)

Board: **ESP32-S3** (QFN56 rev v0.2), embedded **8 MB OPI PSRAM**, **16 MB flash**.
Display: **ST7701S** 480×480 RGB565, capacitive **GT911** touch.
Spectral sensor: **AS7343**. Storage: microSD (SPI, FAT32).

All pin numbers below are from source section 1 (`PINS`) of `chemistry_test.ino` and
are **[VERIFIED]** by the published board config and successful earlier flashes unless
marked otherwise.

## Pin map

| Function | GPIO | Notes |
| --- | --- | --- |
| Sensor I²C SDA / SCL | 2 / 1 | `Wire`, AS7343 at default address |
| SD CS | 42 | Onboard slot only; old GPIO33 **must not** be used |
| SD MOSI | 47 | Shared with display SWSPI |
| SD MISO | 41 | |
| SD SCK | 48 | Shared with display SWSPI |
| LCD DE | 18 | |
| LCD VSYNC | 17 | |
| LCD HSYNC | 16 | |
| LCD PCLK | 21 | |
| LCD R0–R4 | 11, 12, 13, 14, 0 | RGB565 data |
| LCD G0–G5 | 8, 20, 3, 46, 9, 10 | |
| LCD B0–B4 | 4, 5, 6, 7, 15 | |
| LCD backlight | 38 | Active HIGH; set HIGH before `gfx->begin()` |
| Display SWSPI CS | 39 | Init only |
| Display SWSPI SCK | 48 | Shared with SD |
| Display SWSPI MOSI | 47 | Shared with SD |
| Touch I²C SDA / SCL | 19 / 45 | `Wire1`, 100 kHz |
| Native USB D− / D+ | 19 / 20 | **Keep CDC disabled** — D− shares GPIO19 |
| OPI PSRAM CS / CLK | 26 / 30 | Core-reserved; **never reuse GPIO26** |

## Invariants and conflicts

- **GPIO26 conflict (root cause of earlier boot-loop):** the ESP32-S3 OPI PSRAM uses GPIO26
  as its chip select (`CONFIG_SPIRAM_CS_IO=26`). The original SD init used 26, causing
  `TG1WDT_SYS_RST` loops. SD is now on the onboard slot pins (42/47/41/48), initialized
  **after** display init.
- **Shared SPI:** ST7701S SWSPI (SCK=48, MOSI=47) and the SD slot (SCK=48, MOSI=47)
  share two lines. Display init runs first; `SD.begin(42)` at **1 MHz** afterwards works
  because the display driver keeps its own CS (39) high and the card is idle during init.
  Never run sensor/UI code that touches SPI during display init.
- **GPIO19:** GT911 SDA and USB D−. Flashing/using a `USBMode=hwcdc` or
  `CDCOnBoot=cdc` build makes the USB peripheral drive GPIO19 and touch stops responding.
  Use `USBMode=default,CDCOnBoot=default` (see FQBN in `AGENTS.md`).
- **Backlight:** GPIO38 is active HIGH and driven HIGH at the very top of `initDisplay()`
  so a later failure still leaves a lit (black) panel as a visible clue.

## Display init parameters (`initDisplay`)

```text
Arduino_SWSPI: DC=GFX_NOT_DEFINED, CS=39, SCK=48, MOSI=47, MISO=GFX_NOT_DEFINED
RGB panel: DE=18, VSYNC=17, HSYNC=16, PCLK=21
  R0..R4 = 11,12,13,14,0
  G0..G5 = 8,20,3,46,9,10
  B0..B4 = 4,5,6,7,15
HSYNC: polarity=1, front_porch=10, pulse_width=8, back_porch=50
VSYNC: polarity=1, front_porch=10, pulse_width=8, back_porch=20
PCLK: active_neg=0, prefer_speed=12 MHz, useBigEndian=false,
      de_idle_high=0, pclk_idle_high=0, bounce_buffer_size_px=0
Panel init table: st7701_type9_init_operations (Arduino_RGB_Display.h)
480×480, rotation 0, auto_flush=true
```

- LVGL flush: `lvgl_flush()` calls `gfx->draw16bitRGBBitmap(area->x1, area->y1,
  (uint16_t*)px_map, w, h)` and `lv_display_flush_ready(disp)`.
- Partial render buffer: `static uint8_t buf1[480 * 20 * 2]` (19.2 KB, RGB565).

## Touch — GT911 (`initTouch`, `readTouch`)

- Bus: `Wire1`, SDA=19, SCL=45, clock 100 kHz, timeout 50 ms, `delay(100)` after begin.
- Probe order: `0x5D` then `0x14`; `touchReady=true` on first ACK.
- Registers:
  - `0x814E` — status. Bit 7 = buffer ready, low nibble = touch point count.
    Write `0` to clear after every read.
  - `0x8150` — point 1 data. **Correct layout:** `buf[0..1]` = X little-endian,
    `buf[2..3]` = Y little-endian. (An earlier bug used big-endian X from
    `(buf[0]<<8)|buf[1]` and broke touch.)
- Bounds check: accept only `0 <= x < 480 && 0 <= y < 480`; otherwise report released.
- Touch state is registered as `LV_INDEV_TYPE_POINTER` bound to `main_disp`.
- Debug print only on press transition: `[TOUCH] PRESS x=<x> y=<y>` (avoids serial flood).
- `readTouch` strategy: while status bit 7 is set and points > 0, read point data and
  report `LV_INDEV_STATE_PRESSED`; reads that return zero points report release and keep
  the last coordinates.

## SD card (`initSD`)

```cpp
SPI.begin(48, 41, 47, 42);   // SCK, MISO, MOSI, CS
SPI.setFrequency(1000000);
SD.begin(42);
```

- Initializes `/measurements.csv` (`timestamp,patient_id,assay,result,unit,status`) and
  `/reports.csv` (`timestamp,patient_id,panel,assay,result,unit,status`) with headers if
  absent. Latest boot trace showed `SD.begin=0` (no card detected) — see `STATUS.md`.
- Sensor/display/touch are unaffected by a missing card; only calibration/QC/log/report
  persistence is skipped (`if (!sdReady) return`).

## AS7343 sensor (`initSensor`, `readAllChannels`, `wavelengthToChannel`)

- `Wire` on SDA=2, SCL=1. `initSensor()` first scans I2C addresses `0x08..0x77`
  and logs `[SENSOR] Wire.begin(SDA=2,SCL=1)=1 scan: <ACK addresses| none>`, then
  probes `0x39` read-only on the touch bus (`[SENSOR] probe 0x39 on touch bus
  (SDA=19,SCL=45): err=<n>`; 0 = ACK). If `0x39` ACKs on `Wire` it reads the AS7343
  ID register (`[SENSOR] 0x39 ID(0x5A)=0x.. (AS7343 expects 0x81) CFG0=0x..`).
  Then `as7343.begin()`; on success `[SENSOR] AS7343 ready` and `[BOOT] sensor init
  done`, on failure `[SENSOR] AS7343 begin failed` / `[BOOT] sensor init FAILED`
  (`sensorReady = false`).
- **Current device state (2026-12-25): sensor NOT detected.** Boot trace shows
  `scan: none` on GPIO2/1, `probe 0x39 on touch bus ... err=2`, and
  `AS7343 begin failed`. No I2C device ACKs at all on the sensor bus, so check
  AS7343 power (VIN→3V3, GND), SDA→GPIO2, SCL→GPIO1 and connector seating, or
  report the pins the sensor is actually wired to and update `SENSOR_SDA_PIN`/
  `SENSOR_SCL_PIN`.
- `as7343.setGain(AS7343_GAIN_256X)`, `setATIME(29)`, `setASTEP(599)` (~50 ms
  integration) are applied after `begin()` succeeds.
- Readout: one-shot `as7343.readAllChannels(out[18])` — the library starts the
  measurement, waits up to 1000 ms for AVALID, burst-reads all 18 registers and stops.
  A failed read zeroes `out[]` and logs `[SENSOR] readAllChannels failed`. `setup()`
  logs `[SENSOR] AS7343 ready`, `[SENSOR] AS7343 begin failed`, or
  `[BOOT] sensor init FAILED`.
- **Raw register order is hardware auto-SMUX order, NOT wavelength order**
  (Adafruit_AS7343 `DESIGN.md`): index 0 FZ 450, 1 FY 555, 2 FXL 600, 3 NIR 855,
  4 VIS_TL_0, 5 VIS_BR_0, 6 F2 425, 7 F3 475, 8 F4 515, 9 F6 640, 10 VIS_TL_1,
  11 VIS_BR_1, 12 F1 405, 13 F7 690, 14 F8 745, 15 F5 550, 16 VIS_TL_2, 17 VIS_BR_2.
- Firmware assay wavelengths `WAVELENGTHS[12]` = 405, 425, 450, 475, 515, 550, 555,
  600, 640, 690, 745, 855 nm map through `WAVELENGTH_RAW_INDEX[12]` to raw register
  indices 12, 6, 0, 7, 8, 15, 1, 2, 9, 13, 14, 3. `wavelengthToChannel(wl)` returns
  the raw index. Example: 515 nm (creatinine/calcium) → `raw[8]` = F4 515 nm. Before
  the 2026-12-25 fix the code used `raw[4]` = VIS_TL_0 Clear, i.e. every assay read a
  different photodiode than its nominal wavelength (the `R-01` mismatch).
- `rawToAbsorbance(raw, ch)` computes `-log10(raw / blankRaw[ch])`, clamped at 0,
  returns 0 if `blankSet` is false or raw/blank ≤ 1. `blankRaw[18]` is stored in the
  same raw-register order as `readAllChannels()`.
- `Serial0` diagnostics (115200): `[SENSOR] Wire.begin(...) scan: ...`,
  `[SENSOR] 0x39 ID(0x5A)=...`, `[BLANK] raw: <18 values>`, `[ABS] wl=.. raw[i]=..
  blank=.. A=.. [SAT]` per read, `[CAL] boot creatinine|co2 calibrated=.. stdDA=..
  stdAct=..`, `[CAL] <key> kinetic|endpoint ...`, `[KIN] ratio <key> dA=.. stdDA=..
  stdAct=.. cal=.. -> ..`, `[SENSOR] readAllChannels failed`.
- Prerequisites: `sensorReady` is required first; when false the UI reports
  `NO SENSOR` (Result shows `--` + "AS7343 not detected - check SDA=2 SCL=1 wiring",
  red badge, nothing logged) and Blank fails with "sensor not detected". Then
  `blankSet` is required before any Sample/Standard/QC measurement. Creatinine and
  CO2 (ratio kinetics) also need a Standard calibration with `stdDeltaA > 0`;
  otherwise the UI reports `NO BLANK` / `NO STANDARD` instead of 0.00. A Standard
  is rejected (not saved) when there is no blank, endpoint absorbance ≤ 0, or
  kinetic ΔA ≤ 0. Without a detected SD card nothing persists across resets, so
  Blank + Standard must be repeated after each power-up.

## Pin history (do not regress)

- Old SD pins 33 (CS), 25 (MOSI), 26 (MISO), 27 (SCK) must not remain anywhere in the
  code or docs.
- Native `Serial` (USB CDC) is not visible on the CH340 COM4 port; diagnostics use
  `Serial0` (UART0, 115200).
