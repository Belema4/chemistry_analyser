/*
 * Belema Chemistry Analyzer — FULL STANDALONE FIRMWARE v6.0 (LVGL v9.6 adapted)
 * Target: Guition ESP32-4848S040C (ESP32-S3, ST7701S 480x480 RGB, GT911 touch)
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_AS7343.h>
#include <SD.h>
#include <SPI.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <vector>
#include <Preferences.h>

// Declared here so Arduino's auto-generated function prototypes can see them.
struct KineticResult { float deltaA; float activity; };
struct WestgardResult { bool reject; bool warning; String rules; };

// ============================================================
// 1. PINS — Guition ESP32-4848S040C
// ============================================================
#define SENSOR_SDA_PIN    2
#define SENSOR_SCL_PIN    1

// Onboard SD slot (shares SCK/MOSI with ST7701S SWSPI, separate CS)
#define SD_CS_PIN         42
#define SD_MOSI_PIN       47
#define SD_MISO_PIN       41
#define SD_SCK_PIN        48

#define LCD_DE_PIN        18
#define LCD_VSYNC_PIN     17
#define LCD_HSYNC_PIN     16
#define LCD_PCLK_PIN      21
#define LCD_BL_PIN        38
#define LCD_CS_PIN        39
#define LCD_SCK_PIN       48
#define LCD_SDA_PIN       47

#define TOUCH_SDA_PIN     19
#define TOUCH_SCL_PIN     45
#define GT911_ADDR_1      0x5D
#define GT911_ADDR_2      0x14

const char* AP_SSID     = "Belema Chemistry Analyzer";
const char* AP_PASSWORD = "analyzer123";
const char* BLE_NAME    = "Belema Chemistry Analyzer";

const char* CAL_FILE    = "/calibration.json";
const char* LOG_FILE    = "/measurements.csv";
const char* QC_FILE     = "/qc.json";
const char* REPORT_FILE = "/reports.csv";

// ============================================================
// 2. GLOBALS
// ============================================================
Adafruit_AS7343 as7343;
WebServer server(80);

float blankRaw[18] = {0};
bool  blankSet = false;

const uint16_t WAVELENGTHS[12] = {
  405, 425, 450, 475, 515, 550, 555, 600, 640, 690, 745, 855
};
// Adafruit_AS7343::readAllChannels() returns the 18 auto-SMUX data registers in
// hardware cycle order, NOT in wavelength order (see the library's DESIGN.md):
//   0 FZ 450, 1 FY 555, 2 FXL 600, 3 NIR 855, 4 VIS_TL_0, 5 VIS_BR_0,
//   6 F2 425, 7 F3 475, 8 F4 515, 9 F6 640, 10 VIS_TL_1, 11 VIS_BR_1,
//   12 F1 405, 13 F7 690, 14 F8 745, 15 F5 550, 16 VIS_TL_2, 17 VIS_BR_2.
// Map each entry of WAVELENGTHS[] to its raw[18] data-register index.
const uint8_t WAVELENGTH_RAW_INDEX[12] = {
  12, // 405 -> F1
  6,  // 425 -> F2
  0,  // 450 -> FZ
  7,  // 475 -> F3
  8,  // 515 -> F4
  15, // 550 -> F5
  1,  // 555 -> FY
  2,  // 600 -> FXL
  9,  // 640 -> F6
  13, // 690 -> F7
  14, // 745 -> F8
  3   // 855 -> NIR
};

BLEServer*         bleServer = nullptr;
BLECharacteristic* bleTxChar = nullptr;
BLECharacteristic* bleRxChar = nullptr;
bool bleConnected = false;

bool sdReady = false;
bool sensorReady = false;
Arduino_GFX *gfx = nullptr;

// v9: display buffer is uint8_t array, size in BYTES
static uint8_t buf1[480 * 20 * 2];  // 480*20 pixels * 2 bytes (RGB565)
static lv_display_t *main_disp = nullptr;

TwoWire *touchWire = nullptr;
uint8_t gt911Addr = 0;
bool touchReady = false;

// ============================================================
// 3. ASSAYS (unchanged)
// ============================================================
struct AssayDef {
  const char* key;
  const char* name;
  const char* unit;
  const char* range;
  uint16_t    wavelength;
  const char* type;
  float stdAbs;
  float stdConc;
  float kineticFactor;
  float stdDeltaA;
  float stdActivity;
  int   kineticIntervalS;
  bool  useLookup;
  const float (*lookup)[2];
  int   lookupLen;
};

static const float AST_TABLE[][2] = {
  {0.020, 7}, {0.030, 10}, {0.040, 13}, {0.050, 16}, {0.060, 19},
  {0.070, 23}, {0.080, 27}, {0.090, 31}, {0.100, 36}, {0.110, 41},
  {0.120, 47}, {0.130, 52}, {0.140, 59}, {0.150, 67}, {0.160, 76},
  {0.170, 89}
};
static const float ALT_TABLE[][2] = {
  {0.025, 4}, {0.050, 8}, {0.075, 12}, {0.100, 17}, {0.125, 21},
  {0.150, 25}, {0.175, 29}, {0.200, 34}, {0.225, 39}, {0.250, 43},
  {0.275, 48}, {0.300, 52}, {0.325, 57}, {0.350, 62}, {0.375, 67},
  {0.400, 72}, {0.425, 77}, {0.450, 83}, {0.475, 88}, {0.500, 94}
};

static const AssayDef ASSAYS[] = {
  {"sodium",      "Sodium",         "mmol/L", "135 - 150",   415, "endpoint", 3.8, 140.0, 0, 0, 0, 0, false, nullptr, 0},
  {"potassium",   "Potassium",      "mmol/L", "3.5 - 5.5",   425, "endpoint", 5.8, 5.0,   0, 0, 0, 0, false, nullptr, 0},
  {"chloride",    "Chloride",       "mmol/L", "98 - 107",    450, "endpoint", 4.5, 105.0, 0, 0, 0, 0, false, nullptr, 0},
  {"bicarbonate", "Bicarbonate",    "mmol/L", "22 - 28",     475, "endpoint", 2.8, 25.0,  0, 0, 0, 0, false, nullptr, 0},
  {"calcium",     "Calcium",        "mmol/L", "2.2 - 2.5",   515, "endpoint", 4.2, 2.5,   0, 0, 0, 0, false, nullptr, 0},
  {"magnesium",   "Magnesium",      "mmol/L", "0.75 - 0.95", 550, "endpoint", 3.2, 0.85,  0, 0, 0, 0, false, nullptr, 0},
  {"phosphate",   "Phosphate",      "mmol/L", "0.8 - 1.45",  550, "endpoint", 2.5, 1.2,   0, 0, 0, 0, false, nullptr, 0},
  {"creatinine",  "Creatinine",     "umol/L", "60 - 110",    515, "kinetic",  0, 0,     0, 0, 177.0, 30, false, nullptr, 0},
  {"urea",        "Urea",           "mmol/L", "2.5 - 7.8",   475, "endpoint", 3.3, 7.14,  0, 0, 0, 0, false, nullptr, 0},
  {"uric_acid",   "Uric Acid",      "mg/dL",  "3.5 - 7.2",   550, "endpoint", 1.0, 5.0,   0, 0, 0, 0, false, nullptr, 0},
  {"tc",          "Total Chol",     "mmol/L", "< 5.2",       600, "endpoint", 3.2, 5.17,  0, 0, 0, 0, false, nullptr, 0},
  {"hdl",         "HDL",            "mmol/L", "> 1.0",       600, "endpoint", 6.2, 1.3,   0, 0, 0, 0, false, nullptr, 0},
  {"tg",          "Triglycerides",  "mmol/L", "< 1.7",       600, "endpoint", 4.9, 1.7,   0, 0, 0, 0, false, nullptr, 0},
  {"ast",         "AST",            "U/L",    "10 - 40",     690, "kinetic",  0, 0, 1746, 0.100, 40.0, 60, false, nullptr, 0},
  {"alt",         "ALT",            "U/L",    "7 - 56",      690, "kinetic",  0, 0, 1746, 0.100, 56.0, 60, false, nullptr, 0},
  {"ast_color",   "AST (Color)",    "U/L",    "Up to 12",    555, "endpoint", 1.0, 40.0,  0, 0, 0, 0, true, AST_TABLE, 16},
  {"alt_color",   "ALT (Color)",    "U/L",    "Up to 12",    555, "endpoint", 1.0, 56.0,  0, 0, 0, 0, true, ALT_TABLE, 20},
  {"alp",         "ALP",            "U/L",    "44 - 147",    405, "kinetic",  0, 0, 2714, 0.150, 147.0, 60, false, nullptr, 0},
  {"ggt",         "GGT",            "U/L",    "8 - 61",      405, "kinetic",  0, 0, 1159, 0.080, 61.0, 60, false, nullptr, 0},
  {"amylase",     "Amylase",        "U/L",    "13 - 53",     405, "kinetic",  0, 0, 3178, 0.0167, 53.0, 60, false, nullptr, 0},
  {"lipase",      "Lipase",         "U/L",    "13 - 60",     550, "kinetic",  0, 0, 2244, 0.0267, 60.0, 60, false, nullptr, 0},
  {"tbili",       "Total Bili",     "umol/L", "3.4 - 20.5",  600, "endpoint", 0, 0,   185, 0, 0, 0, false, nullptr, 0},
  {"dbili",       "Direct Bili",    "umol/L", "0 - 5.1",     550, "endpoint", 0, 0,   246, 0, 0, 0, false, nullptr, 0},
  {"tprotein",    "Total Protein",  "g/L",    "60 - 80",     550, "endpoint", 0.797, 70.0, 0, 0, 0, 0, false, nullptr, 0},
  {"albumin",     "Albumin",        "g/L",    "35 - 50",     640, "endpoint", 1.81, 42.0,  0, 0, 0, 0, false, nullptr, 0},
  {"haemoglobin", "Haemoglobin",    "g/dL",   "12 - 16",     600, "endpoint", 1.0, 15.0,  0, 0, 0, 0, false, nullptr, 0},
  {"co2",         "CO2 (Kinetic)",  "mmol/L", "22 - 29",     405, "kinetic",  0, 0, 1.0, 0.1, 25.0, 60, false, nullptr, 0},
  {"co2_end",     "CO2 (Endpoint)", "mmol/L", "22 - 29",     515, "endpoint", 0, 25.0, 0, 0, 0, 0, false, nullptr, 0},
};
const int ASSAY_COUNT = sizeof(ASSAYS) / sizeof(ASSAYS[0]);

struct AssayCal {
  float stdAbs = 0;
  float stdConc = 0;
  float kineticFactor = 0;
  float stdDeltaA = 0;
  float stdActivity = 0;
  bool  calibrated = false;
};
AssayCal cal[ASSAY_COUNT];

struct QCEntry { float value; float target; float sd; bool pass; uint32_t ts; };
std::vector<QCEntry> qcData[ASSAY_COUNT][3];
struct QCTarget { float target = 0; float sd = 0; bool set = false; };
QCTarget qcTarget[ASSAY_COUNT][3];

struct PanelItem { int assayIdx; float value; String status; };
struct PanelRun { String patientId; String panelName; uint32_t ts; std::vector<PanelItem> items; };

String patientId = "";
int currentAssay = 0;
std::vector<int> currentPanel;
PanelRun lastPanelRun;

// UI
lv_obj_t *scr_home, *scr_assay, *scr_patient, *scr_cal, *scr_result, *scr_qc,
         *scr_log, *scr_panel, *scr_report;
lv_obj_t *lbl_home_assay, *lbl_home_patient, *lbl_home_status;
lv_obj_t *lbl_result_value, *lbl_result_status, *lbl_result_assay, *lbl_result_unit, *lbl_result_range;
lv_obj_t *lbl_cal_info, *lbl_qc_info;
lv_obj_t *assay_list, *panel_list, *qc_list, *log_list, *report_list;
lv_obj_t *ta_patient, *ta_qc_target, *ta_qc_sd;
lv_obj_t *kb_patient, *kb_qc, *lbl_panel_info;
lv_obj_t *scr_analysis = nullptr;
lv_obj_t *lbl_analysis_countdown = nullptr;
lv_obj_t *analysis_chart = nullptr;
lv_chart_series_t *analysis_series = nullptr;
lv_obj_t *analysisPrevScr = nullptr;
unsigned long analysisStartMs = 0;
bool graphOn = true;  // Live graph overlay for screen tests; persisted (Preferences "ui")
lv_obj_t *lbl_analysis_assay = nullptr;
lv_obj_t *lbl_analysis_abs = nullptr;

// ============================================================
// 4. SENSOR + MATH (unchanged)
// ============================================================
bool initSensor() {
  bool wireOk = Wire.begin(SENSOR_SDA_PIN, SENSOR_SCL_PIN);
  delay(5);
  Serial0.printf("[SENSOR] Wire.begin(SDA=%d,SCL=%d)=%d scan:", SENSOR_SDA_PIN, SENSOR_SCL_PIN, wireOk ? 1 : 0);
  int found = 0;
  bool ack39 = false;
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial0.printf(" 0x%02X", addr);
      found++;
      if (addr == 0x39) ack39 = true;
    }
  }
  if (found == 0) Serial0.print(" none");
  Serial0.println();
  // Read-only probe of 0x39 on the touch bus, in case the sensor is wired there.
  Wire1.beginTransmission(0x39);
  Serial0.printf("[SENSOR] probe 0x39 on touch bus (SDA=%d,SCL=%d): err=%u\n",
                 TOUCH_SDA_PIN, TOUCH_SCL_PIN, Wire1.endTransmission());
  if (ack39) {
    // Same bank switch the library uses, to report the chip ID at 0x5A.
    Wire.beginTransmission(0x39); Wire.write(0xBF); Wire.endTransmission(false);
    Wire.requestFrom((uint8_t)0x39, (uint8_t)1);
    uint8_t cfg0 = Wire.available() ? Wire.read() : 0;
    Wire.beginTransmission(0x39); Wire.write(0xBF); Wire.write((uint8_t)(cfg0 | 0x10)); Wire.endTransmission();
    Wire.beginTransmission(0x39); Wire.write(0x5A); Wire.endTransmission(false);
    Wire.requestFrom((uint8_t)0x39, (uint8_t)1);
    uint8_t chip = Wire.available() ? Wire.read() : 0;
    Wire.beginTransmission(0x39); Wire.write(0xBF); Wire.write((uint8_t)(cfg0 & ~0x10)); Wire.endTransmission();
    Serial0.printf("[SENSOR] 0x39 ID(0x5A)=0x%02X (AS7343 expects 0x81) CFG0=0x%02X\n", chip, cfg0);
  }
  if (!as7343.begin()) {
    Serial0.println("[SENSOR] AS7343 begin failed");
    return false;
  }
  as7343.setGain(AS7343_GAIN_256X);
  as7343.setATIME(29);
  as7343.setASTEP(599);
  Serial0.println("[SENSOR] AS7343 ready");
  return true;
}
// One-shot 18-channel read. The library starts the measurement, waits for AVALID
// (up to 1000 ms) and stops it again; a failed read leaves out[] zeroed.
void readAllChannels(uint16_t out[18]) {
  for (int i = 0; i < 18; i++) out[i] = 0;
  if (!as7343.readAllChannels(out))
    Serial0.println("[SENSOR] readAllChannels failed");
}
float rawToAbsorbance(uint16_t raw, uint8_t ch) {
  if (!blankSet) return 0.0f;
  float r = (float)raw, b = blankRaw[ch];
  if (b <= 1.0f || r <= 1.0f) return 0.0f;
  float a = -log10f(r / b);
  return (a < 0.0f) ? 0.0f : a;
}
// Returns the raw[18] index of the AS7343 channel nearest to wl.
int wavelengthToChannel(uint16_t wl) {
  int best = 0; uint16_t diff = 65535;
  for (int i = 0; i < 12; i++) {
    uint16_t d = abs((int)WAVELENGTHS[i] - (int)wl);
    if (d < diff) { diff = d; best = i; }
  }
  return WAVELENGTH_RAW_INDEX[best];
}
float readAbsorbanceAt(uint16_t wl) {
  uint16_t raw[18]; readAllChannels(raw);
  int ch = wavelengthToChannel(wl);
  float a = rawToAbsorbance(raw[ch], ch);
  Serial0.printf("[ABS] wl=%u raw[%d]=%u blank=%.0f A=%.4f%s\n",
                 wl, ch, raw[ch], blankRaw[ch], a, raw[ch] >= 65535 ? " SAT" : "");
  return a;
}
float interpolateLookup(const float (*table)[2], int len, float x) {
  if (len <= 0) return 0;
  if (x <= table[0][0]) return (x / table[0][0]) * table[0][1];
  if (x >= table[len-1][0]) {
    float slope = (table[len-1][1] - table[len-2][1]) / (table[len-1][0] - table[len-2][0]);
    return table[len-1][1] + slope * (x - table[len-1][0]);
  }
  for (int i = 0; i < len - 1; i++) {
    if (x >= table[i][0] && x <= table[i+1][0]) {
      float slope = (table[i+1][1] - table[i][1]) / (table[i+1][0] - table[i][0]);
      return table[i][1] + slope * (x - table[i][0]);
    }
  }
  return 0;
}
float calculateEndpoint(int idx, float sampleAbs, float serumBlankAbs) {
  const AssayDef& a = ASSAYS[idx]; AssayCal& c = cal[idx];
  if (a.useLookup) {
    float net = sampleAbs - serumBlankAbs; if (net < 0) net = 0;
    return interpolateLookup(a.lookup, a.lookupLen, net);
  }
  if (strcmp(a.key, "tbili") == 0 || strcmp(a.key, "dbili") == 0) {
    float factor = (strcmp(a.key, "tbili") == 0) ? 185.0f : 246.0f;
    float net = sampleAbs - serumBlankAbs; if (net < 0) net = 0;
    return net * factor;
  }
  float stdAbs = c.calibrated && c.stdAbs > 0 ? c.stdAbs : a.stdAbs;
  float stdConc = c.calibrated && c.stdConc > 0 ? c.stdConc : a.stdConc;
  if (stdAbs <= 0) return 0;
  float net = sampleAbs - serumBlankAbs; if (net < 0) net = 0;
  return (net / stdAbs) * stdConc;
}
float calculateKineticFactor(int idx, float deltaA, float intervalSec) {
  const AssayDef& a = ASSAYS[idx]; AssayCal& c = cal[idx];
  float factor = c.calibrated && c.kineticFactor > 0 ? c.kineticFactor : a.kineticFactor;
  return (deltaA / (intervalSec / 60.0f)) * factor;
}
float calculateKineticRatio(int idx, float deltaASample) {
  AssayCal& c = cal[idx];
  float r = 0;
  if (c.calibrated && c.stdDeltaA > 0 && c.stdActivity > 0)
    r = (deltaASample / c.stdDeltaA) * c.stdActivity;
  Serial0.printf("[KIN] ratio %s dA=%.4f stdDA=%.4f stdAct=%.1f cal=%d -> %.2f\n",
                 ASSAYS[idx].key, deltaASample, c.stdDeltaA, c.stdActivity,
                 c.calibrated ? 1 : 0, r);
  return r;
}
String determineStatus(const char* range, float value) {
  String r = String(range); r.replace(" ", "");
  if (r.indexOf('-') > 0) {
    int p = r.indexOf('-');
    float low = r.substring(0, p).toFloat();
    float high = r.substring(p + 1).toFloat();
    if (value < low) return "LOW";
    if (value > high) return "HIGH";
    return "NORMAL";
  }
  if (r.startsWith("<")) return value > r.substring(1).toFloat() ? "HIGH" : "NORMAL";
  if (r.startsWith(">")) return value < r.substring(1).toFloat() ? "LOW" : "NORMAL";
  return "NORMAL";
}

// ============================================================
// 5. KINETIC (unchanged)
// ============================================================
// ============================================================
// 5b. LIVE ANALYSIS GRAPH (helpers used by runKinetic)
// ============================================================
void analysisUpdateCountdown() {
  char buf[32];
  snprintf(buf, sizeof(buf), "Elapsed: %lu s", (millis() - analysisStartMs) / 1000);
  lv_label_set_text(lbl_analysis_countdown, buf);
}

// lv_timer_handler() returns immediately when called from inside an event callback
// (LVGL's "already_running" guard), so the wait loop must force a render with
// lv_refr_now() or the overlay and chart updates are never drawn until the run ends.
void waitForMs(unsigned long ms) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    analysisUpdateCountdown();
    lv_refr_now(NULL);
    delay(50);
  }
  analysisUpdateCountdown();
  lv_refr_now(NULL);
}

void addAnalysisPoint(float sec, float value) {
  if (!graphOn) return;
  int32_t x = (int32_t)sec;
  int32_t y = (int32_t)(value * 100.0f);
  lv_chart_set_next_value2(analysis_chart, analysis_series, x, y);
  lv_chart_refresh(analysis_chart);
  if (lbl_analysis_abs) {
    String s = "A = " + String(value, 3) + " @ " +
               String((unsigned long)(sec + 0.5f)) + " s";
    lv_label_set_text(lbl_analysis_abs, s.c_str());
  }
  lv_refr_now(NULL);
}

void analysisShow(int idx, bool endpoint) {
  analysisPrevScr = lv_screen_active();
  analysisStartMs = millis();
  // Fresh trace per test (delete + recreate the series) and per-mode time axis.
  if (analysis_chart && analysis_series) {
    lv_chart_remove_series(analysis_chart, analysis_series);
    analysis_series = lv_chart_add_series(analysis_chart, lv_color_hex(0xFFFFFF), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_axis_range(analysis_chart, LV_CHART_AXIS_PRIMARY_X, 0, endpoint ? 10 : 120);
    lv_chart_refresh(analysis_chart);
  }
  if (lbl_analysis_assay) {
    char buf[96];
    snprintf(buf, sizeof(buf), "%s - %d nm - %s", ASSAYS[idx].name,
             ASSAYS[idx].wavelength, endpoint ? "endpoint 10 s window" : "kinetic");
    lv_label_set_text(lbl_analysis_assay, buf);
  }
  if (lbl_analysis_abs) lv_label_set_text(lbl_analysis_abs, "A = --");
  showScreen(scr_analysis);
  lv_refr_now(NULL);
}

void analysisRestore() {
  if (!graphOn) return;
  showScreen(analysisPrevScr);
  lv_refr_now(NULL);
}

void graphLoad() {
  Preferences prefs;
  if (prefs.begin("ui", true)) {
    graphOn = prefs.getBool("graph", true);
    prefs.end();
  }
}
void graphSave() {
  Preferences prefs;
  if (prefs.begin("ui", false)) {
    prefs.putBool("graph", graphOn);
    prefs.end();
  }
}

KineticResult runKinetic(int idx) {
  KineticResult kr = {0, 0};
  const AssayDef& a = ASSAYS[idx];
  int interval = a.kineticIntervalS > 0 ? a.kineticIntervalS : 60;

  // Show the live-analysis overlay (countdown + chart) while the run is in progress.
  if (graphOn) analysisShow(idx, false);
  analysisUpdateCountdown();

  if (strcmp(a.key, "creatinine") == 0) {
    waitForMs(30000);
    float a30 = readAbsorbanceAt(a.wavelength);
    addAnalysisPoint((millis() - analysisStartMs) / 1000.0f, a30);
    waitForMs(90000);
    float a120 = readAbsorbanceAt(a.wavelength);
    addAnalysisPoint((millis() - analysisStartMs) / 1000.0f, a120);
    kr.deltaA = a120 - a30;
    kr.activity = calculateKineticRatio(idx, kr.deltaA);
    analysisRestore();
    return kr;
  }
  if (strcmp(a.key, "co2") == 0) {
    float a0 = readAbsorbanceAt(a.wavelength);
    addAnalysisPoint(0.0f, a0);
    waitForMs(60000);
    float a1 = readAbsorbanceAt(a.wavelength);
    addAnalysisPoint((millis() - analysisStartMs) / 1000.0f, a1);
    waitForMs(60000);
    float a2 = readAbsorbanceAt(a.wavelength);
    addAnalysisPoint((millis() - analysisStartMs) / 1000.0f, a2);
    kr.deltaA = a0 - a2;
    kr.activity = calculateKineticRatio(idx, kr.deltaA);
    analysisRestore();
    return kr;
  }
  float a1 = readAbsorbanceAt(a.wavelength);
  addAnalysisPoint(0.0f, a1);
  waitForMs(interval * 1000);
  float a2 = readAbsorbanceAt(a.wavelength);
  addAnalysisPoint((millis() - analysisStartMs) / 1000.0f, a2);
  kr.deltaA = a2 - a1;
  kr.activity = calculateKineticFactor(idx, kr.deltaA, interval);
  analysisRestore();
  return kr;
}

// ============================================================
// 6. STORAGE (unchanged)
// ============================================================
bool initSD() {
  Serial0.printf("[SD] SPI.begin sck=%d miso=%d mosi=%d cs=%d\n",
                 SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  SPI.setFrequency(1000000);
  Serial0.println("[SD] SD.begin");
  bool ok = SD.begin(SD_CS_PIN);
  Serial0.printf("[SD] SD.begin=%d\n", ok);
  if (!ok) return false;
  if (!SD.exists(LOG_FILE)) {
    File f = SD.open(LOG_FILE, FILE_WRITE);
    if (f) { f.println("timestamp,patient_id,assay,result,unit,status"); f.close(); }
  }
  if (!SD.exists(REPORT_FILE)) {
    File f = SD.open(REPORT_FILE, FILE_WRITE);
    if (f) { f.println("timestamp,patient_id,panel,assay,result,unit,status"); f.close(); }
  }
  return true;
}
void logResult(const String& pid, const char* assayKey, float result,
               const char* unit, const char* status) {
  if (!sdReady) return;
  File f = SD.open(LOG_FILE, FILE_APPEND);
  if (!f) return;
  f.printf("%lu,%s,%s,%.4f,%s,%s\n",
           (unsigned long)millis(), pid.c_str(), assayKey, result, unit, status);
  f.close();
}
void saveReport(const PanelRun& run) {
  if (!sdReady) return;
  File f = SD.open(REPORT_FILE, FILE_APPEND);
  if (!f) return;
  for (const auto& it : run.items) {
    const AssayDef& a = ASSAYS[it.assayIdx];
    f.printf("%lu,%s,%s,%s,%.4f,%s,%s\n",
             (unsigned long)run.ts, run.patientId.c_str(), run.panelName.c_str(),
             a.key, it.value, a.unit, it.status.c_str());
  }
  f.close();
}
void saveCalibration() {
  if (!sdReady) return;
  StaticJsonDocument<2048> doc;
  for (int i = 0; i < ASSAY_COUNT; i++) {
    JsonObject c = doc.createNestedObject(ASSAYS[i].key);
    c["stdAbs"] = cal[i].stdAbs;
    c["stdConc"] = cal[i].stdConc;
    c["kineticFactor"] = cal[i].kineticFactor;
    c["stdDeltaA"] = cal[i].stdDeltaA;
    c["stdActivity"] = cal[i].stdActivity;
    c["calibrated"] = cal[i].calibrated;
  }
  doc["blankSet"] = blankSet;
  JsonArray br = doc.createNestedArray("blankRaw");
  for (int i = 0; i < 18; i++) br.add(blankRaw[i]);
  File f = SD.open(CAL_FILE, FILE_WRITE);
  if (f) { serializeJson(doc, f); f.close(); }
}
void loadCalibration() {
  if (!sdReady || !SD.exists(CAL_FILE)) return;
  File f = SD.open(CAL_FILE, FILE_READ);
  if (!f) return;
  StaticJsonDocument<2048> doc;
  if (deserializeJson(doc, f)) { f.close(); return; }
  f.close();
  if (doc.containsKey("blankRaw")) {
    JsonArray br = doc["blankRaw"];
    for (int i = 0; i < 18 && i < br.size(); i++) blankRaw[i] = br[i].as<float>();
  }
  blankSet = doc["blankSet"] | false;
  for (int i = 0; i < ASSAY_COUNT; i++) {
    if (doc.containsKey(ASSAYS[i].key)) {
      JsonObject c = doc[ASSAYS[i].key];
      cal[i].stdAbs = c["stdAbs"] | 0.0f;
      cal[i].stdConc = c["stdConc"] | 0.0f;
      cal[i].kineticFactor = c["kineticFactor"] | 0.0f;
      cal[i].stdDeltaA = c["stdDeltaA"] | 0.0f;
      cal[i].stdActivity = c["stdActivity"] | 0.0f;
      cal[i].calibrated = c["calibrated"] | false;
    }
  }
}
void saveQC() {
  if (!sdReady) return;
  StaticJsonDocument<4096> doc;
  for (int i = 0; i < ASSAY_COUNT; i++) {
    JsonObject ao = doc.createNestedObject(ASSAYS[i].key);
    for (int l = 0; l < 3; l++) {
      JsonObject lo = ao.createNestedObject(String("L") + (l + 1));
      lo["target"] = qcTarget[i][l].target;
      lo["sd"] = qcTarget[i][l].sd;
      lo["set"] = qcTarget[i][l].set;
      JsonArray arr = lo.createNestedArray("data");
      for (auto& e : qcData[i][l]) {
        JsonArray item = arr.createNestedArray();
        item.add(e.value); item.add(e.target); item.add(e.sd);
        item.add(e.pass); item.add(e.ts);
      }
    }
  }
  File f = SD.open(QC_FILE, FILE_WRITE);
  if (f) { serializeJson(doc, f); f.close(); }
}
void loadQC() {
  if (!sdReady || !SD.exists(QC_FILE)) return;
  File f = SD.open(QC_FILE, FILE_READ);
  if (!f) return;
  StaticJsonDocument<4096> doc;
  if (deserializeJson(doc, f)) { f.close(); return; }
  f.close();
  for (int i = 0; i < ASSAY_COUNT; i++) {
    if (!doc.containsKey(ASSAYS[i].key)) continue;
    JsonObject ao = doc[ASSAYS[i].key];
    for (int l = 0; l < 3; l++) {
      String k = String("L") + (l + 1);
      if (!ao.containsKey(k)) continue;
      JsonObject lo = ao[k];
      qcTarget[i][l].target = lo["target"] | 0.0f;
      qcTarget[i][l].sd = lo["sd"] | 0.0f;
      qcTarget[i][l].set = lo["set"] | false;
      if (lo.containsKey("data")) {
        JsonArray qcHistory = lo["data"].as<JsonArray>();
        for (JsonVariant item : qcHistory) {
          QCEntry e;
          e.value = item[0]; e.target = item[1]; e.sd = item[2];
          e.pass = item[3]; e.ts = item[4];
          qcData[i][l].push_back(e);
        }
      }
    }
  }
}

// ============================================================
// 7. WESTGARD (unchanged)
// ============================================================
WestgardResult evalWestgard(int idx, int lvl, float value) {
  WestgardResult r = {false, false, ""};
  if (!qcTarget[idx][lvl].set || qcTarget[idx][lvl].sd <= 0) {
    r.warning = true; r.rules = "No target/SD"; return r;
  }
  float mean = qcTarget[idx][lvl].target;
  float sd = qcTarget[idx][lvl].sd;
  float z = (value - mean) / sd;

  if (fabs(z) > 3) { r.reject = true; r.rules += "1-3s "; }
  else if (fabs(z) > 2) { r.warning = true; r.rules += "1-2s "; }

  auto& v = qcData[idx][lvl];
  if (v.size() >= 1) {
    float zPrev = (v.back().value - mean) / sd;
    if ((z > 2 && zPrev > 2) || (z < -2 && zPrev < -2)) {
      r.reject = true; r.rules += "2-2s ";
    }
    if ((z > 0 && zPrev < 0) && fabs(z - zPrev) > 4) {
      r.reject = true; r.rules += "R-4s ";
    }
  }
  if (v.size() >= 9) {
    bool sameSide = true;
    for (int i = v.size() - 9; i < (int)v.size(); i++) {
      if ((v[i].value - mean) * (z) < 0) { sameSide = false; break; }
    }
    if (sameSide) { r.reject = true; r.rules += "10x "; }
  }
  if (v.size() >= 3) {
    float z1 = (v[v.size() - 1].value - mean) / sd;
    float z2 = (v[v.size() - 2].value - mean) / sd;
    float z3 = (v[v.size() - 3].value - mean) / sd;
    if ((z1 > 1 && z2 > 1 && z3 > 1) || (z1 < -1 && z2 < -1 && z3 < -1)) {
      r.reject = true; r.rules += "3-1s ";
    }
  }
  return r;
}

// ============================================================
// 8. TOUCH / DISPLAY (v9 API)
// ============================================================
bool gt911WriteReg(uint16_t reg, uint8_t val) {
  touchWire->beginTransmission(gt911Addr);
  touchWire->write(reg >> 8); touchWire->write(reg & 0xFF); touchWire->write(val);
  return touchWire->endTransmission() == 0;
}
bool gt911ReadReg(uint16_t reg, uint8_t *buf, uint8_t len) {
  touchWire->beginTransmission(gt911Addr);
  touchWire->write(reg >> 8); touchWire->write(reg & 0xFF);
  if (touchWire->endTransmission(false) != 0) return false;
  if (touchWire->requestFrom(gt911Addr, len) != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = touchWire->read();
  return true;
}
bool initTouch() {
  touchWire = &Wire1;
  touchWire->begin(TOUCH_SDA_PIN, TOUCH_SCL_PIN);
  touchWire->setClock(100000);
  touchWire->setTimeOut(50);
  delay(100);
  Serial0.printf("[TOUCH] probing SDA=%d SCL=%d\n", TOUCH_SDA_PIN, TOUCH_SCL_PIN);
  touchWire->beginTransmission(GT911_ADDR_1);
  if (touchWire->endTransmission() == 0) {
    gt911Addr = GT911_ADDR_1;
  } else {
    touchWire->beginTransmission(GT911_ADDR_2);
    if (touchWire->endTransmission() == 0) gt911Addr = GT911_ADDR_2;
    else {
      Serial0.println("[TOUCH] ERROR: no GT911 found at 0x5D or 0x14");
      return false;
    }
  }
  touchReady = true;
  Serial0.printf("[TOUCH] GT911 ready at 0x%02X\n", gt911Addr);
  return true;
}
void readTouch(lv_indev_t *indev, lv_indev_data_t *data) {
  static int16_t lastX = 0, lastY = 0;
  static bool wasPressed = false;
  if (!touchReady) { data->state = LV_INDEV_STATE_RELEASED; return; }
  uint8_t status = 0;
  if (!gt911ReadReg(0x814E, &status, 1)) { data->state = LV_INDEV_STATE_RELEASED; wasPressed = false; return; }
  if (status & 0x80) {
    uint8_t points = status & 0x0F;
    if (points > 0) {
      uint8_t buf[8];
      if (gt911ReadReg(0x8150, buf, 8)) {
        // GT911 point 1 at 0x8150: X_L, X_H, Y_L, Y_H
        lastX = (uint16_t)(buf[1] << 8) | buf[0];
        lastY = (uint16_t)(buf[3] << 8) | buf[2];
        if (lastX >= 0 && lastX < 480 && lastY >= 0 && lastY < 480) {
          data->point.x = lastX; data->point.y = lastY;
          data->state = LV_INDEV_STATE_PRESSED;
          if (!wasPressed) { Serial0.printf("[TOUCH] PRESS x=%d y=%d\n", lastX, lastY); wasPressed = true; }
        } else {
          data->state = LV_INDEV_STATE_RELEASED;
          wasPressed = false;
        }
      }
    } else {
      data->state = LV_INDEV_STATE_RELEASED;
      wasPressed = false;
      data->point.x = lastX; data->point.y = lastY;
    }
    gt911WriteReg(0x814E, 0);
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
    wasPressed = false;
    data->point.x = lastX; data->point.y = lastY;
  }
}

// v9 flush callback: px_map is uint8_t*
static void lvgl_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t*)px_map, w, h);
  lv_display_flush_ready(disp);
}

void initDisplay() {
  // Backlight first so a panel-init failure is still visible
  pinMode(LCD_BL_PIN, OUTPUT);
  digitalWrite(LCD_BL_PIN, HIGH);
  Serial0.println("[DISP] backlight ON");

  Arduino_DataBus *bus = new Arduino_SWSPI(
    GFX_NOT_DEFINED /* DC */, 39 /* CS */,
    48 /* SCK */, 47 /* SDA or MOSI */, GFX_NOT_DEFINED /* MISO */);

  Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    18 /* DE */, 17 /* VSYNC */, 16 /* HSYNC */, 21 /* PCLK */,
    11 /* R0 */, 12 /* R1 */, 13 /* R2 */, 14 /* R3 */, 0 /* R4 */,
    8 /* G0 */, 20 /* G1 */, 3 /* G2 */, 46 /* G3 */, 9 /* G4 */, 10 /* G5 */,
    4 /* B0 */, 5 /* B1 */, 6 /* B2 */, 7 /* B3 */, 15 /* B4 */,
    1 /* hsync_polarity */, 10 /* hsync_front_porch */, 8 /* hsync_pulse_width */, 50 /* hsync_back_porch */,
    1 /* vsync_polarity */, 10 /* vsync_front_porch */, 8 /* vsync_pulse_width */, 20 /* vsync_back_porch */,
    0 /* pclk_active_neg */, 12000000 /* prefer_speed */, false /* useBigEndian */,
    0 /* de_idle_high */, 0 /* pclk_idle_high */, 0 /* bounce_buffer_size_px */);

  gfx = new Arduino_RGB_Display(
    480 /* width */, 480 /* height */, rgbpanel, 0 /* rotation */, true /* auto_flush */,
    bus, GFX_NOT_DEFINED /* RST */, st7701_type9_init_operations, sizeof(st7701_type9_init_operations));
  Serial0.println("[DISP] gfx->begin()");
  if (!gfx->begin()) {
    Serial0.println("[DISP] ERROR: gfx->begin() failed");
    return;
  }
  Serial0.println("[DISP] gfx ready");
  gfx->fillScreen(RGB565_BLACK);

  lv_init();

  // v9: create display, set flush, set buffers in BYTES
  main_disp = lv_display_create(480, 480);
  lv_display_set_flush_cb(main_disp, lvgl_flush);
  lv_display_set_buffers(main_disp, buf1, NULL, sizeof(buf1), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_default(main_disp);

  if (initTouch()) {
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, readTouch);
    lv_indev_set_display(indev, main_disp);
  }
}

// ============================================================
// 9. UI HELPERS (v9 API)
// ============================================================
// ---- Belema theme palette ----
#define COL_BG          lv_color_hex(0x0B1220)
#define COL_SURFACE     lv_color_hex(0x121C2E)
#define COL_SURFACE2    lv_color_hex(0x1B2940)
#define COL_BORDER      lv_color_hex(0x26364F)
#define COL_TEXT        lv_color_hex(0xF1F5F9)
#define COL_MUTED       lv_color_hex(0x94A3B8)
#define COL_PRIMARY     lv_color_hex(0x14B8A6)
#define COL_ACCENT      lv_color_hex(0x38BDF8)
#define COL_PURPLE      lv_color_hex(0x8B5CF6)
#define COL_AMBER       lv_color_hex(0xF59E0B)
#define COL_OK          lv_color_hex(0x22C55E)
#define COL_ERR         lv_color_hex(0xEF4444)
#define COL_BLUE        lv_color_hex(0x3B82F6)
#define COL_ON_PRIMARY  lv_color_hex(0x052E2B)
#define COL_CARD_PRESS  lv_color_hex(0x24364F)

void showScreen(lv_obj_t* scr) { lv_screen_load(scr); }  // v9

void styleScreen(lv_obj_t* scr) {
  lv_obj_set_style_bg_color(scr, COL_BG, 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_all(scr, 0, 0);
  lv_obj_set_style_border_width(scr, 0, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

// Top app bar with title, optional subtitle and teal accent line
lv_obj_t* makeHeader(lv_obj_t* scr, const char* title, const char* subtitle) {
  lv_obj_t* hdr = lv_obj_create(scr);
  lv_obj_set_size(hdr, 480, 60);
  lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_bg_color(hdr, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(hdr, 0, 0);
  lv_obj_set_style_radius(hdr, 0, 0);
  lv_obj_set_style_pad_all(hdr, 0, 0);
  lv_obj_remove_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* t = lv_label_create(hdr);
  lv_label_set_text(t, title);
  lv_obj_set_style_text_color(t, COL_TEXT, 0);
  lv_obj_set_style_text_font(t, &lv_font_montserrat_18, 0);
  if (subtitle) {
    lv_obj_set_style_text_font(t, &lv_font_montserrat_18, 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 16, 8);
    lv_obj_t* s = lv_label_create(hdr);
    lv_label_set_text(s, subtitle);
    lv_obj_set_style_text_color(s, COL_PRIMARY, 0);
    lv_obj_set_style_text_font(s, &lv_font_montserrat_12, 0);
    lv_obj_align(s, LV_ALIGN_TOP_LEFT, 16, 33);
  } else {
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 16, 0);
  }
  lv_obj_t* bar = lv_obj_create(hdr);
  lv_obj_set_size(bar, 480, 3);
  lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_color(bar, COL_PRIMARY, 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
  return hdr;
}

lv_obj_t* makeBtnColored(lv_obj_t* parent, const char* text, lv_event_cb_t cb,
                         int w, int h, lv_align_t align, int x, int y,
                         lv_color_t bg, lv_color_t fg, const lv_font_t* font, int radius) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_size(b, w, h);
  lv_obj_align(b, align, x, y);
  lv_obj_set_style_bg_color(b, bg, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, radius, 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_set_style_shadow_width(b, 12, 0);
  lv_obj_set_style_shadow_color(b, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_opa(b, LV_OPA_30, 0);
  lv_obj_set_style_shadow_offset_y(b, 3, 0);
  lv_obj_set_style_bg_color(b, lv_color_darken(bg, 22), LV_STATE_PRESSED);
  lv_obj_set_style_shadow_offset_y(b, 0, LV_STATE_PRESSED);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_color(l, fg, 0);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(l);
  return b;
}

lv_obj_t* makeBtn(lv_obj_t* parent, const char* text, lv_event_cb_t cb,
                  int w, int h, lv_align_t align, int x, int y) {
  return makeBtnColored(parent, text, cb, w, h, align, x, y, COL_PRIMARY, COL_ON_PRIMARY, &lv_font_montserrat_16, 14);
}

lv_obj_t* makeGhostBtn(lv_obj_t* parent, const char* text, lv_event_cb_t cb,
                       int w, int h, lv_align_t align, int x, int y) {
  return makeBtnColored(parent, text, cb, w, h, align, x, y, COL_SURFACE2, COL_TEXT, &lv_font_montserrat_16, 14);
}

// A dark card-style home tile with a colored left accent strip and subtitle.
lv_obj_t* makeTile(lv_obj_t* parent, const char* title, const char* subtitle,
                   lv_color_t accent, lv_event_cb_t cb, int x, int y) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_size(b, 144, 64);
  lv_obj_align(b, LV_ALIGN_TOP_LEFT, x, y);
  lv_obj_set_style_bg_color(b, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, 14, 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_style_border_color(b, COL_BORDER, 0);
  lv_obj_set_style_border_color(b, accent, LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(b, COL_CARD_PRESS, LV_STATE_PRESSED);
  lv_obj_set_style_shadow_width(b, 10, 0);
  lv_obj_set_style_shadow_color(b, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_opa(b, LV_OPA_20, 0);
  lv_obj_set_style_shadow_offset_y(b, 3, 0);
  lv_obj_set_style_shadow_offset_y(b, 0, LV_STATE_PRESSED);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_set_style_clip_corner(b, true, 0);

  lv_obj_t* strip = lv_obj_create(b);
  lv_obj_set_size(strip, 5, 64);
  lv_obj_align(strip, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_set_style_bg_color(strip, accent, 0);
  lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(strip, 0, 0);
  lv_obj_set_style_radius(strip, 0, 0);
  lv_obj_set_style_pad_all(strip, 0, 0);
  lv_obj_remove_flag(strip, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(strip, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t* t = lv_label_create(b);
  lv_label_set_text(t, title);
  lv_obj_set_style_text_color(t, COL_TEXT, 0);
  lv_obj_set_style_text_font(t, &lv_font_montserrat_16, 0);
  lv_obj_align(t, LV_ALIGN_TOP_LEFT, 16, 10);

  lv_obj_t* s = lv_label_create(b);
  lv_label_set_text(s, subtitle);
  lv_obj_set_style_text_color(s, accent, 0);
  lv_obj_set_style_text_font(s, &lv_font_montserrat_12, 0);
  lv_obj_align(s, LV_ALIGN_TOP_LEFT, 16, 35);

  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  return b;
}

// Small rounded status pill/bar label placed below the header.
lv_obj_t* makePillLabel(lv_obj_t* parent, int w, int h, int y) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_size(l, w, h);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
  lv_obj_set_style_bg_color(l, COL_SURFACE2, 0);
  lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(l, 10, 0);
  lv_obj_set_style_text_color(l, COL_PRIMARY, 0);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_pad_top(l, (h - 18) / 2, 0);
  lv_obj_set_style_pad_hor(l, 8, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  return l;
}

// Soft keyboard styled to match the dark theme; hidden until a field is tapped.
void styleKeyboard(lv_obj_t* kb, lv_keyboard_mode_t mode) {
  lv_obj_set_size(kb, 464, 224);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, -6);
  lv_obj_set_style_bg_color(kb, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(kb, 1, 0);
  lv_obj_set_style_border_color(kb, COL_BORDER, 0);
  lv_obj_set_style_radius(kb, 16, 0);
  lv_obj_set_style_pad_all(kb, 6, 0);
  lv_obj_set_style_pad_row(kb, 5, 0);
  lv_obj_set_style_pad_column(kb, 5, 0);
  lv_obj_set_style_bg_color(kb, COL_SURFACE2, LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_text_color(kb, COL_TEXT, LV_PART_ITEMS);
  lv_obj_set_style_text_font(kb, &lv_font_montserrat_16, LV_PART_ITEMS);
  lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
  lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(kb, COL_PRIMARY, LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_text_color(kb, COL_ON_PRIMARY, LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(kb, COL_PRIMARY, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(kb, COL_ON_PRIMARY, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_keyboard_set_mode(kb, mode);
  lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

void showKeyboard(lv_obj_t* kb, lv_obj_t* ta) {
  lv_obj_remove_flag(kb, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(kb);
  lv_keyboard_set_textarea(kb, ta);
}

void hideKeyboard(lv_obj_t* kb) {
  lv_keyboard_set_textarea(kb, NULL);
  lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t* makeCard(lv_obj_t* parent, int w, int h, lv_align_t align, int x, int y) {
  lv_obj_t* c = lv_obj_create(parent);
  lv_obj_set_size(c, w, h);
  lv_obj_align(c, align, x, y);
  lv_obj_set_style_bg_color(c, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(c, 16, 0);
  lv_obj_set_style_border_width(c, 1, 0);
  lv_obj_set_style_border_color(c, COL_BORDER, 0);
  lv_obj_set_style_pad_all(c, 14, 0);
  lv_obj_set_style_shadow_width(c, 14, 0);
  lv_obj_set_style_shadow_color(c, lv_color_hex(0x000000), 0);
  lv_obj_set_style_shadow_opa(c, LV_OPA_20, 0);
  lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  return c;
}

void styleTextarea(lv_obj_t* ta) {
  lv_obj_set_style_bg_color(ta, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(ta, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(ta, COL_BORDER, 0);
  lv_obj_set_style_border_width(ta, 1, 0);
  lv_obj_set_style_border_color(ta, COL_PRIMARY, LV_STATE_FOCUSED);
  lv_obj_set_style_border_width(ta, 2, LV_STATE_FOCUSED);
  lv_obj_set_style_radius(ta, 12, 0);
  lv_obj_set_style_text_color(ta, COL_TEXT, 0);
  lv_obj_set_style_text_font(ta, &lv_font_montserrat_16, 0);
  lv_obj_set_style_pad_hor(ta, 12, 0);
  lv_obj_set_style_pad_ver(ta, 8, 0);
  lv_obj_set_style_bg_color(ta, COL_PRIMARY, LV_PART_CURSOR);
  lv_obj_set_style_bg_opa(ta, LV_OPA_COVER, LV_PART_CURSOR);
  lv_obj_set_style_width(ta, 2, LV_PART_CURSOR);
  lv_obj_set_style_text_color(ta, COL_MUTED, LV_PART_TEXTAREA_PLACEHOLDER);
}

lv_obj_t* makeList(lv_obj_t* parent, int w, int h, int x, int y) {
  lv_obj_t* list = lv_list_create(parent);
  lv_obj_set_size(list, w, h);
  lv_obj_align(list, LV_ALIGN_CENTER, x, y);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_set_style_pad_all(list, 2, 0);
  lv_obj_set_style_pad_row(list, 6, 0);
  lv_obj_set_style_pad_column(list, 0, 0);
  lv_obj_set_style_bg_color(list, COL_PRIMARY, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(list, LV_OPA_60, LV_PART_SCROLLBAR);
  lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
  lv_obj_set_style_radius(list, 2, LV_PART_SCROLLBAR);
  return list;
}

void clearList(lv_obj_t* list) {
  lv_obj_clean(list);
}

lv_obj_t* addListRow(lv_obj_t* list, const char* text, lv_event_cb_t cb, void* user_data) {
  lv_obj_t* btn = lv_list_add_button(list, NULL, text);  // v9
  lv_obj_set_height(btn, 46);
  lv_obj_set_style_bg_color(btn, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(btn, 12, 0);
  lv_obj_set_style_border_width(btn, 1, 0);
  lv_obj_set_style_border_color(btn, COL_BORDER, 0);
  lv_obj_set_style_border_color(btn, COL_PRIMARY, LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(btn, COL_SURFACE2, LV_STATE_PRESSED);
  lv_obj_set_style_pad_hor(btn, 14, 0);
  lv_obj_set_style_text_color(btn, COL_TEXT, 0);
  lv_obj_set_style_text_font(btn, &lv_font_montserrat_16, 0);
  lv_obj_t* lbl = lv_obj_get_child(btn, 0);
  if (lbl) {
    lv_obj_set_style_text_color(lbl, COL_TEXT, 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
  }
  if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);
  else lv_obj_remove_flag(btn, LV_OBJ_FLAG_CLICKABLE);
  return btn;
}

// v9: no lv_list_add_text, use a muted non-clickable caption row
void addListText(lv_obj_t* list, const char* text) {
  lv_obj_t* btn = lv_list_add_button(list, NULL, text);  // v9
  lv_obj_set_height(btn, 28);
  lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(btn, 0, 0);
  lv_obj_set_style_pad_hor(btn, 6, 0);
  lv_obj_set_style_text_color(btn, COL_MUTED, 0);
  lv_obj_set_style_text_font(btn, &lv_font_montserrat_12, 0);
  lv_obj_t* lbl = lv_obj_get_child(btn, 0);
  if (lbl) {
    lv_obj_set_style_text_color(lbl, COL_MUTED, 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
  }
  lv_obj_remove_flag(btn, LV_OBJ_FLAG_CLICKABLE);  // v9: clear_flag -> remove_flag
}

// Compact non-interactive data line (used for log entries)
void addListLine(lv_obj_t* list, const char* text) {
  lv_obj_t* btn = lv_list_add_button(list, NULL, text);  // v9
  lv_obj_set_height(btn, 36);
  lv_obj_set_style_bg_color(btn, COL_SURFACE, 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(btn, 10, 0);
  lv_obj_set_style_border_width(btn, 1, 0);
  lv_obj_set_style_border_color(btn, COL_BORDER, 0);
  lv_obj_set_style_pad_hor(btn, 10, 0);
  lv_obj_t* lbl = lv_obj_get_child(btn, 0);
  if (lbl) {
    lv_obj_set_style_text_color(lbl, COL_MUTED, 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
  }
  lv_obj_remove_flag(btn, LV_OBJ_FLAG_CLICKABLE);
}

void addBackButton(lv_obj_t* scr, lv_event_cb_t cb) {
  makeGhostBtn(scr, "Back", cb, 452, 48, LV_ALIGN_BOTTOM_MID, 0, -12);
}

void setResultBadge(lv_obj_t* lbl, const char* st) {
  lv_color_t c = COL_OK;
  if (strcmp(st, "HIGH") == 0) c = COL_ERR;
  else if (strcmp(st, "LOW") == 0) c = COL_AMBER;
  else if (strncmp(st, "NO ", 3) == 0) c = COL_ERR;
  lv_label_set_text(lbl, st);
  lv_obj_set_style_bg_color(lbl, c, 0);
  lv_obj_set_style_bg_opa(lbl, LV_OPA_COVER, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(0x081018), 0);
}

// ============================================================
// 10. ACTIONS (unchanged logic, uses v9 helpers)
// ============================================================
bool performBlank() {
  if (!sensorReady) {
    Serial0.println("[BLANK] FAILED: sensor not detected - not saved");
    return false;
  }
  uint16_t raw[18]; readAllChannels(raw);
  Serial0.print("[BLANK] raw:");
  bool any = false;
  for (int i = 0; i < 18; i++) {
    Serial0.printf(" %u", raw[i]);
    if (raw[i] > 0) any = true;
  }
  Serial0.println();
  if (!any) {
    Serial0.println("[BLANK] FAILED: all channels 0 (sensor read failed)");
    return false;
  }
  for (int i = 0; i < 18; i++) blankRaw[i] = (float)raw[i];
  blankSet = true;
  saveCalibration();
  return true;
}
bool performStandardCalibration() {
  const AssayDef& a = ASSAYS[currentAssay];
  if (!blankSet) {
    Serial0.printf("[CAL] %s standard FAILED: no blank - not saved\n", a.key);
    return false;
  }
  if (strcmp(a.type, "endpoint") == 0) {
    float absVal = readAbsorbanceAt(a.wavelength);
    if (absVal <= 0.0f) {
      Serial0.printf("[CAL] %s endpoint FAILED abs=%.4f - not saved\n", a.key, absVal);
      return false;
    }
    cal[currentAssay].stdAbs = absVal;
    cal[currentAssay].stdConc = a.stdConc;
    cal[currentAssay].calibrated = true;
    saveCalibration();
    Serial0.printf("[CAL] %s endpoint stdAbs=%.4f stdConc=%.2f calibrated=1\n",
                   a.key, absVal, a.stdConc);
    return true;
  }
  if (strcmp(a.type, "kinetic") == 0) {
    KineticResult kr = runKinetic(currentAssay);
    if (kr.deltaA <= 0.0f) {
      Serial0.printf("[CAL] %s kinetic FAILED dA=%.4f - not saved\n", a.key, kr.deltaA);
      return false;
    }
    cal[currentAssay].stdDeltaA = kr.deltaA;
    cal[currentAssay].stdActivity = a.stdActivity;
    cal[currentAssay].kineticFactor = a.kineticFactor;
    cal[currentAssay].calibrated = true;
    saveCalibration();
    Serial0.printf("[CAL] %s kinetic stdDeltaA=%.4f stdActivity=%.1f calibrated=1 (sd=%d)\n",
                   a.key, kr.deltaA, a.stdActivity, sdReady ? 1 : 0);
    return true;
  }
  return false;
}
bool assayNeedsRatioStandard(int idx) {
  const AssayDef& a = ASSAYS[idx];
  return strcmp(a.type, "kinetic") == 0 &&
         (strcmp(a.key, "creatinine") == 0 || strcmp(a.key, "co2") == 0);
}
float measureAssay(int idx, String& statusOut) {
  const AssayDef& a = ASSAYS[idx];
  if (!sensorReady) { statusOut = "NO SENSOR"; return 0; }
  if (!blankSet) { statusOut = "NO BLANK"; return 0; }
  if (assayNeedsRatioStandard(idx) &&
      (!cal[idx].calibrated || cal[idx].stdDeltaA <= 0)) {
    statusOut = "NO STANDARD"; return 0;
  }
  float result = 0;
  if (strcmp(a.type, "endpoint") == 0) {
    float absVal = readAbsorbanceAt(a.wavelength);
    result = calculateEndpoint(idx, absVal, 0);
  } else if (strcmp(a.type, "kinetic") == 0) {
    result = runKinetic(idx).activity;
  }
  statusOut = determineStatus(a.range, result);
  return result;
}
// Screen endpoint test with live graph: 10 samples, 1 s apart, over a 10 s
// window; result uses the median absorbance. Same guards/status conventions
// as measureAssay. API/BLE/QC/Panel paths keep the instant single read.
float measureEndpointScreen(int idx, String& statusOut) {
  const AssayDef& a = ASSAYS[idx];
  if (!sensorReady) { statusOut = "NO SENSOR"; return 0; }
  if (!blankSet) { statusOut = "NO BLANK"; return 0; }
  float absVal;
  if (graphOn) {
    analysisShow(idx, true);
    float samples[10];
    for (int i = 0; i < 10; i++) {
      samples[i] = readAbsorbanceAt(a.wavelength);
      addAnalysisPoint((millis() - analysisStartMs) / 1000.0f, samples[i]);
      if (i < 9) waitForMs(1000);
    }
    for (int i = 0; i < 10; i++)
      for (int j = i + 1; j < 10; j++)
        if (samples[j] < samples[i]) { float t = samples[i]; samples[i] = samples[j]; samples[j] = t; }
    absVal = (samples[4] + samples[5]) * 0.5f;
    analysisRestore();
  } else {
    absVal = readAbsorbanceAt(a.wavelength);
  }
  float result = calculateEndpoint(idx, absVal, 0);
  statusOut = determineStatus(a.range, result);
  return result;
}

void runQCCheck(int level) {
  String status;
  float v = measureAssay(currentAssay, status);
  if (status.startsWith("NO ")) {
    String msg = (status == "NO SENSOR") ? "Blocked: sensor not detected"
              : (status == "NO BLANK")  ? "Blocked: tap Blank first"
                                        : "Blocked: run Standard first";
    lv_label_set_text(lbl_qc_info, msg.c_str());
    lv_obj_set_style_text_color(lbl_qc_info, COL_ERR, 0);
    return;
  }
  QCEntry e;
  e.value = v;
  e.target = qcTarget[currentAssay][level].target;
  e.sd = qcTarget[currentAssay][level].sd;
  WestgardResult wg = evalWestgard(currentAssay, level, v);
  e.pass = !wg.reject;
  e.ts = millis();
  qcData[currentAssay][level].push_back(e);
  saveQC();
  String msg = String("L") + (level + 1) + " = " + String(v, 2) + "  " + (wg.reject ? "REJECT " : "OK ");
  if (wg.rules.length() > 0) msg += wg.rules;
  lv_label_set_text(lbl_qc_info, msg.c_str());
  lv_obj_set_style_text_color(lbl_qc_info, wg.reject ? COL_ERR : COL_OK, 0);
  refreshQCList();
}

// ============================================================
// 11. SCREEN REFRESH + BUILDERS (v9 API)
// ============================================================
void refreshHome() {
  const AssayDef& a = ASSAYS[currentAssay];
  lv_label_set_text_fmt(lbl_home_assay, "Assay: %s", a.name);
  if (patientId.length() > 0)
    lv_label_set_text_fmt(lbl_home_patient, "Patient: %s", patientId.c_str());
  else
    lv_label_set_text(lbl_home_patient, "Patient: (none)");
  lv_label_set_text_fmt(lbl_home_status, "Blank: %s | Sensor: %s | SD: %s | Panel: %d | Graph: %s",
                        blankSet ? "OK" : "NO", sensorReady ? "OK" : "NO",
                        sdReady ? "OK" : "NO", (int)currentPanel.size(),
                        graphOn ? "ON" : "OFF");
}

void refreshAssayList() {
  clearList(assay_list);
  for (int i = 0; i < ASSAY_COUNT; i++) {
    char buf[96];
    if (i == currentAssay) snprintf(buf, sizeof(buf), "%s  (active)", ASSAYS[i].name);
    else snprintf(buf, sizeof(buf), "%s", ASSAYS[i].name);
    lv_obj_t* row = addListRow(assay_list, buf, [](lv_event_t* e) {
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      currentAssay = idx;
      refreshHome();
      showScreen(scr_home);
    }, (void*)(intptr_t)i);
    if (i == currentAssay) {
      lv_obj_set_style_border_color(row, COL_PRIMARY, 0);
      lv_obj_t* lbl = lv_obj_get_child(row, 0);
      if (lbl) lv_obj_set_style_text_color(lbl, COL_PRIMARY, 0);
    }
  }
}

void refreshPanelList() {
  clearList(panel_list);
  lv_label_set_text_fmt(lbl_panel_info, "Panel: %d assay(s) selected", (int)currentPanel.size());
  addListText(panel_list, "In panel - tap to remove");
  if (currentPanel.empty()) addListText(panel_list, "  No assays selected yet");
  for (size_t k = 0; k < currentPanel.size(); k++) {
    int idx = currentPanel[k];
    char buf[96];
    snprintf(buf, sizeof(buf), "-  %s", ASSAYS[idx].name);
    lv_obj_t* row = addListRow(panel_list, buf, [](lv_event_t* e) {
      int pos = (int)(intptr_t)lv_event_get_user_data(e);
      if (pos >= 0 && pos < (int)currentPanel.size()) {
        currentPanel.erase(currentPanel.begin() + pos);
        refreshPanelList();
        refreshHome();
      }
    }, (void*)(intptr_t)k);
    lv_obj_t* lbl = lv_obj_get_child(row, 0);
    if (lbl) lv_obj_set_style_text_color(lbl, COL_AMBER, 0);
  }
  addListText(panel_list, "Add assay - tap to add");
  bool anyAvailable = false;
  for (int i = 0; i < ASSAY_COUNT; i++) {
    bool inPanel = false;
    for (int idx : currentPanel) if (idx == i) { inPanel = true; break; }
    if (inPanel) continue;
    anyAvailable = true;
    addListRow(panel_list, ASSAYS[i].name, [](lv_event_t* e) {
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      currentPanel.push_back(idx);
      refreshPanelList();
      refreshHome();
    }, (void*)(intptr_t)i);
  }
  if (!anyAvailable) addListText(panel_list, "  All assays are already in the panel");
}

void refreshQCList() {
  clearList(qc_list);
  addListText(qc_list, "Recent QC entries - newest first");
  bool any = false;
  for (int l = 0; l < 3; l++) {
    auto& v = qcData[currentAssay][l];
    int start = max(0, (int)v.size() - 10);
    for (int i = (int)v.size() - 1; i >= start; i--) {
      auto& e = v[i];
      float z = (e.sd > 0) ? (e.value - e.target) / e.sd : 0;
      char buf[96];
      snprintf(buf, sizeof(buf), "L%d   %.2f   z=%+.2f   %s",
               l + 1, e.value, z, e.pass ? "PASS" : "FAIL");
      lv_obj_t* item = addListRow(qc_list, buf, nullptr, nullptr);
      lv_obj_set_height(item, 40);
      if (!e.pass) {
        lv_obj_set_style_bg_color(item, lv_color_hex(0x2A1418), 0);
        lv_obj_set_style_border_color(item, COL_ERR, 0);
        lv_obj_t* lbl = lv_obj_get_child(item, 0);
        if (lbl) lv_obj_set_style_text_color(lbl, lv_color_hex(0xFECACA), 0);
      }
      any = true;
    }
  }
  if (!any) addListText(qc_list, "  No QC runs recorded for this assay");
}

void refreshQCScreen() {
  char buf[96];
  snprintf(buf, sizeof(buf), "%s   |   L1 %d   L2 %d   L3 %d",
           ASSAYS[currentAssay].name,
           (int)qcData[currentAssay][0].size(),
           (int)qcData[currentAssay][1].size(),
           (int)qcData[currentAssay][2].size());
  lv_label_set_text(lbl_qc_info, buf);
  lv_obj_set_style_text_color(lbl_qc_info, COL_PRIMARY, 0);
  refreshQCList();
}

void refreshLogList() {
  clearList(log_list);
  if (!sdReady) { addListText(log_list, "SD card not ready - logs unavailable"); return; }
  File f = SD.open(LOG_FILE, FILE_READ);
  if (!f) { addListText(log_list, "No log file on SD card"); return; }
  size_t sz = f.size();
  size_t start = sz > 2048 ? sz - 2048 : 0;
  f.seek(start);
  std::vector<String> lines;
  String cur = "";
  while (f.available()) {
    char c = f.read();
    if (c == '\n') { lines.push_back(cur); cur = ""; }
    else if (c != '\r') cur += c;
  }
  if (cur.length() > 0) lines.push_back(cur);
  f.close();
  for (int i = max(0, (int)lines.size() - 20); i < (int)lines.size(); i++) {
    addListLine(log_list, lines[i].c_str());
  }
}

void refreshReportList() {
  clearList(report_list);
  addListText(report_list, (String("Patient: ") + lastPanelRun.patientId).c_str());
  addListText(report_list, (String("Panel: ") + lastPanelRun.panelName).c_str());
  for (const auto& it : lastPanelRun.items) {
    const AssayDef& a = ASSAYS[it.assayIdx];
    char buf[128];
    if (it.status.startsWith("NO "))
      snprintf(buf, sizeof(buf), "%s: --   [%s]", a.name, it.status.c_str());
    else
      snprintf(buf, sizeof(buf), "%s: %.2f %s   [%s]",
               a.name, it.value, a.unit, it.status.c_str());
    lv_color_t c = COL_OK;
    if (it.status == "HIGH" || it.status.startsWith("NO ")) c = COL_ERR;
    else if (it.status == "LOW") c = COL_AMBER;
    lv_obj_t* item = addListRow(report_list, buf, nullptr, nullptr);
    lv_obj_set_style_border_color(item, c, 0);
    lv_obj_t* lbl = lv_obj_get_child(item, 0);
    if (lbl) lv_obj_set_style_text_color(lbl, c, 0);
  }
}

// ---- on-screen keyboard handlers ----
static void onPatientKbEvent(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  hideKeyboard(kb_patient);
  if (code == LV_EVENT_READY) {
    patientId = String(lv_textarea_get_text(ta_patient));
    patientId.trim();
    refreshHome();
    showScreen(scr_home);
  }
}
static void onQcKbEvent(lv_event_t* e) {
  (void)e;
  hideKeyboard(kb_qc);
}

// ---------- Screen builders (v9 API) ----------
void buildHomeScreen() {
  scr_home = lv_obj_create(NULL);
  styleScreen(scr_home);
  makeHeader(scr_home, "Belema Chemistry Analyzer", "Standalone Analyzer  |  v6.0");

  // Live status card
  lv_obj_t* info = makeCard(scr_home, 452, 96, LV_ALIGN_TOP_MID, 0, 68);
  lbl_home_assay = lv_label_create(info);
  lv_label_set_text(lbl_home_assay, "Assay:");
  lv_obj_set_style_text_color(lbl_home_assay, COL_TEXT, 0);
  lv_obj_set_style_text_font(lbl_home_assay, &lv_font_montserrat_20, 0);
  lv_obj_align(lbl_home_assay, LV_ALIGN_TOP_LEFT, 0, -2);

  lbl_home_patient = lv_label_create(info);
  lv_label_set_text(lbl_home_patient, "Patient:");
  lv_obj_set_style_text_color(lbl_home_patient, COL_ACCENT, 0);
  lv_obj_set_style_text_font(lbl_home_patient, &lv_font_montserrat_16, 0);
  lv_obj_align(lbl_home_patient, LV_ALIGN_TOP_LEFT, 0, 28);

  lbl_home_status = lv_label_create(info);
  lv_label_set_text(lbl_home_status, "");
  lv_obj_set_style_text_color(lbl_home_status, COL_MUTED, 0);
  lv_obj_set_style_text_font(lbl_home_status, &lv_font_montserrat_12, 0);
  lv_obj_align(lbl_home_status, LV_ALIGN_TOP_LEFT, 0, 50);

  // Feature tiles (2 rows x 3)
  makeTile(scr_home, "Assay", "Select test", COL_ACCENT,
           [](lv_event_t*) { refreshAssayList(); showScreen(scr_assay); }, 14, 170);
  makeTile(scr_home, "Patient", "Patient ID", COL_PURPLE, [](lv_event_t*) {
    hideKeyboard(kb_patient);
    lv_textarea_set_text(ta_patient, patientId.c_str());
    showScreen(scr_patient);
  }, 168, 170);
  makeTile(scr_home, "Panel", "Build profile", COL_AMBER,
           [](lv_event_t*) { refreshPanelList(); showScreen(scr_panel); }, 322, 170);
  makeTile(scr_home, "Calib", "Blank & std", COL_OK,
           [](lv_event_t*) { showScreen(scr_cal); }, 14, 242);
  makeTile(scr_home, "QC", "Westgard rules", COL_PRIMARY,
           [](lv_event_t*) { hideKeyboard(kb_qc); refreshQCScreen(); showScreen(scr_qc); }, 168, 242);
  makeTile(scr_home, "Log", "Audit trail", lv_color_hex(0xF472B6),
           [](lv_event_t*) { refreshLogList(); showScreen(scr_log); }, 322, 242);

  // Primary workflow actions (2 x 2)
  makeBtnColored(scr_home, "Blank", [](lv_event_t*) {
    bool ok = performBlank();
    refreshHome();
    if (!ok) lv_label_set_text(lbl_home_status,
      sensorReady ? "Blank FAILED: no sensor signal"
                  : "Blank FAILED: sensor not detected (check wiring)");
  }, 220, 62, LV_ALIGN_TOP_LEFT, 16, 318, COL_SURFACE2, COL_TEXT, &lv_font_montserrat_16, 14);
  makeBtnColored(scr_home, "Standard", [](lv_event_t*) {
    bool ok = performStandardCalibration();
    refreshHome();
    if (!ok) lv_label_set_text(lbl_home_status, "Standard FAILED: not saved");
  }, 220, 62, LV_ALIGN_TOP_LEFT, 244, 318, COL_SURFACE2, COL_PRIMARY, &lv_font_montserrat_16, 14);
  makeBtnColored(scr_home, "Sample", [](lv_event_t*) {
    String st;
    float v = (strcmp(ASSAYS[currentAssay].type, "endpoint") == 0)
              ? measureEndpointScreen(currentAssay, st)
              : measureAssay(currentAssay, st);
    bool blocked = st.startsWith("NO ");
    lv_label_set_text_fmt(lbl_result_assay, "%s", ASSAYS[currentAssay].name);
    if (blocked) {
      // Don't show a misleading 0.00 when the prerequisites are missing.
      lv_label_set_text(lbl_result_value, "--");
      lv_label_set_text(lbl_result_unit, "");
      lv_label_set_text(lbl_result_range,
        st == "NO SENSOR" ? "AS7343 not detected - check SDA=2 SCL=1 wiring"
        : st == "NO BLANK" ? "Tap Blank first with water in the cuvette"
                           : "Tap Standard first with the assay standard");
    } else {
      // LVGL's built-in printf has float support disabled (LV_USE_FLOAT 0), so "%f"
      // prints a literal "f"; format the value with String() instead.
      lv_label_set_text(lbl_result_value, String(v, 2).c_str());
      lv_label_set_text_fmt(lbl_result_unit, "%s", ASSAYS[currentAssay].unit);
      lv_label_set_text_fmt(lbl_result_range, "Reference: %s %s",
                            ASSAYS[currentAssay].range, ASSAYS[currentAssay].unit);
    }
    setResultBadge(lbl_result_status, st.c_str());
    if (!blocked)
      logResult(patientId, ASSAYS[currentAssay].key, v, ASSAYS[currentAssay].unit, st.c_str());
    showScreen(scr_result);
  }, 220, 62, LV_ALIGN_TOP_LEFT, 16, 388, COL_PRIMARY, COL_ON_PRIMARY, &lv_font_montserrat_16, 14);
  makeBtnColored(scr_home, "Run Panel", [](lv_event_t*) {
    if (currentPanel.empty()) {
      lv_label_set_text(lbl_home_status, "Panel is empty - add assays in Panel first");
      return;
    }
    PanelRun run;
    run.patientId = patientId;
    char pname[48];
    snprintf(pname, sizeof(pname), "Custom panel (%d assays)", (int)currentPanel.size());
    run.panelName = pname;
    run.ts = millis();
    for (int idx : currentPanel) {
      String st; float v = measureAssay(idx, st);
      run.items.push_back({idx, v, st});
    }
    lastPanelRun = run;
    saveReport(run);
    refreshReportList();
    showScreen(scr_report);
  }, 220, 62, LV_ALIGN_TOP_LEFT, 244, 388, COL_PURPLE, COL_TEXT, &lv_font_montserrat_16, 14);
}

void buildAssayScreen() {
  scr_assay = lv_obj_create(NULL);
  styleScreen(scr_assay);
  makeHeader(scr_assay, "Select Assay", "Tap an assay to make it active");
  assay_list = makeList(scr_assay, 452, 324, 0, 2);
  addBackButton(scr_assay, [](lv_event_t*) { showScreen(scr_home); });
}

void buildPatientScreen() {
  scr_patient = lv_obj_create(NULL);
  styleScreen(scr_patient);
  makeHeader(scr_patient, "Patient", "Enter or review the patient ID");

  lv_obj_t* card = makeCard(scr_patient, 452, 136, LV_ALIGN_TOP_MID, 0, 80);
  lv_obj_t* cap = lv_label_create(card);
  lv_label_set_text(cap, "PATIENT ID");
  lv_obj_set_style_text_color(cap, COL_PRIMARY, 0);
  lv_obj_set_style_text_font(cap, &lv_font_montserrat_12, 0);
  lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 0, 0);

  ta_patient = lv_textarea_create(card);
  lv_obj_set_size(ta_patient, 424, 56);
  lv_obj_align(ta_patient, LV_ALIGN_TOP_MID, 0, 26);
  lv_textarea_set_one_line(ta_patient, true);
  lv_textarea_set_max_length(ta_patient, 32);
  lv_textarea_set_placeholder_text(ta_patient, "e.g. PAT-001");
  styleTextarea(ta_patient);
  lv_obj_add_event_cb(ta_patient, [](lv_event_t*) { showKeyboard(kb_patient, ta_patient); },
                      LV_EVENT_CLICKED, NULL);

  makeBtn(scr_patient, "Save", [](lv_event_t*) {
    patientId = String(lv_textarea_get_text(ta_patient));
    patientId.trim();
    hideKeyboard(kb_patient);
    refreshHome(); showScreen(scr_home);
  }, 218, 60, LV_ALIGN_TOP_LEFT, 16, 236);
  makeGhostBtn(scr_patient, "Cancel", [](lv_event_t*) {
    hideKeyboard(kb_patient);
    showScreen(scr_home);
  }, 218, 60, LV_ALIGN_TOP_LEFT, 246, 236);

  lv_obj_t* hint = lv_label_create(scr_patient);
  lv_label_set_text(hint, "The saved ID is shown on the home screen and included in logs and reports.");
  lv_obj_set_style_text_color(hint, COL_MUTED, 0);
  lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(hint, 420);
  lv_obj_set_style_text_line_space(hint, 2, 0);
  lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 316);

  kb_patient = lv_keyboard_create(scr_patient);
  styleKeyboard(kb_patient, LV_KEYBOARD_MODE_TEXT_LOWER);
  lv_obj_add_event_cb(kb_patient, onPatientKbEvent, LV_EVENT_READY, NULL);
  lv_obj_add_event_cb(kb_patient, onPatientKbEvent, LV_EVENT_CANCEL, NULL);
}

void buildPanelScreen() {
  scr_panel = lv_obj_create(NULL);
  styleScreen(scr_panel);
  makeHeader(scr_panel, "Panel Builder", "Tap assays to add or remove");
  lbl_panel_info = makePillLabel(scr_panel, 452, 34, 68);
  panel_list = makeList(scr_panel, 452, 292, 0, 18);
  addBackButton(scr_panel, [](lv_event_t*) { refreshHome(); showScreen(scr_home); });
}

void buildCalScreen() {
  scr_cal = lv_obj_create(NULL);
  styleScreen(scr_cal);
  makeHeader(scr_cal, "Calibration", "Blank and standard workflow");

  lv_obj_t* card = makeCard(scr_cal, 452, 132, LV_ALIGN_TOP_MID, 0, 80);
  lv_obj_t* cap = lv_label_create(card);
  lv_label_set_text(cap, "CALIBRATION STATUS");
  lv_obj_set_style_text_color(cap, COL_PRIMARY, 0);
  lv_obj_set_style_text_font(cap, &lv_font_montserrat_12, 0);
  lv_obj_align(cap, LV_ALIGN_TOP_LEFT, 0, 0);

  lbl_cal_info = lv_label_create(card);
  lv_obj_set_size(lbl_cal_info, 420, 70);
  lv_obj_set_style_text_font(lbl_cal_info, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_cal_info, COL_TEXT, 0);
  lv_obj_set_style_text_align(lbl_cal_info, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(lbl_cal_info, LV_LABEL_LONG_WRAP);
  lv_label_set_text(lbl_cal_info, "Ready for calibration");
  lv_obj_align(lbl_cal_info, LV_ALIGN_TOP_MID, 0, 28);

  makeBtnColored(scr_cal, "Blank", [](lv_event_t*) {
    bool ok = performBlank();
    lv_obj_set_style_text_color(lbl_cal_info, ok ? COL_OK : COL_ERR, 0);
    lv_label_set_text(lbl_cal_info, ok ? "Blank captured\nAbsorbance baseline updated"
                                       : "Blank FAILED\nNo sensor signal - not saved");
  }, 218, 84, LV_ALIGN_TOP_LEFT, 16, 232, COL_SURFACE2, COL_ACCENT, &lv_font_montserrat_18, 16);
  makeBtnColored(scr_cal, "Standard", [](lv_event_t*) {
    bool ok = performStandardCalibration();
    lv_obj_set_style_text_color(lbl_cal_info, ok ? COL_OK : COL_ERR, 0);
    lv_label_set_text(lbl_cal_info, ok ? "Standard calibrated\nFactor saved for active assay"
                                       : "Standard FAILED\nNo valid reading - not saved");
  }, 218, 84, LV_ALIGN_TOP_LEFT, 246, 232, COL_PRIMARY, COL_ON_PRIMARY, &lv_font_montserrat_18, 16);

  // Live-graph toggle (all screen tests; persisted in Preferences "ui").
  lv_obj_t* sw_graph = lv_switch_create(scr_cal);
  lv_obj_set_size(sw_graph, 70, 34);
  lv_obj_align(sw_graph, LV_ALIGN_TOP_LEFT, 16, 324);
  if (graphOn) lv_obj_add_state(sw_graph, LV_STATE_CHECKED);
  lv_obj_add_event_cb(sw_graph, [](lv_event_t* e) {
    graphOn = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
    graphSave();
    refreshHome();
  }, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_t* glbl = lv_label_create(scr_cal);
  lv_label_set_text(glbl, "Live graph (all tests)");
  lv_obj_set_style_text_color(glbl, COL_TEXT, 0);
  lv_obj_set_style_text_font(glbl, &lv_font_montserrat_16, 0);
  lv_obj_align(glbl, LV_ALIGN_TOP_LEFT, 100, 330);

  lv_obj_t* hint = lv_label_create(scr_cal);
  lv_label_set_text(hint, "Blank sets the absorbance baseline. Standard stores the calibration factor for the active assay.");
  lv_obj_set_style_text_color(hint, COL_MUTED, 0);
  lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(hint, 420);
  lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 364);

  addBackButton(scr_cal, [](lv_event_t*) { refreshHome(); showScreen(scr_home); });
}

void buildQCScreen() {
  scr_qc = lv_obj_create(NULL);
  styleScreen(scr_qc);
  makeHeader(scr_qc, "Quality Control", "Levey-Jennings / Westgard rules");

  lbl_qc_info = makePillLabel(scr_qc, 452, 34, 68);

  ta_qc_target = lv_textarea_create(scr_qc);
  lv_obj_set_size(ta_qc_target, 266, 44);
  lv_obj_align(ta_qc_target, LV_ALIGN_TOP_LEFT, 14, 110);
  lv_textarea_set_one_line(ta_qc_target, true);
  lv_textarea_set_max_length(ta_qc_target, 10);
  lv_textarea_set_placeholder_text(ta_qc_target, "Target");
  styleTextarea(ta_qc_target);
  lv_obj_add_event_cb(ta_qc_target, [](lv_event_t*) { showKeyboard(kb_qc, ta_qc_target); },
                      LV_EVENT_CLICKED, NULL);

  ta_qc_sd = lv_textarea_create(scr_qc);
  lv_obj_set_size(ta_qc_sd, 176, 44);
  lv_obj_align(ta_qc_sd, LV_ALIGN_TOP_LEFT, 290, 110);
  lv_textarea_set_one_line(ta_qc_sd, true);
  lv_textarea_set_max_length(ta_qc_sd, 10);
  lv_textarea_set_placeholder_text(ta_qc_sd, "SD");
  styleTextarea(ta_qc_sd);
  lv_obj_add_event_cb(ta_qc_sd, [](lv_event_t*) { showKeyboard(kb_qc, ta_qc_sd); },
                      LV_EVENT_CLICKED, NULL);

  // Set level targets (ghost buttons)
  makeBtnColored(scr_qc, "Set L1", [](lv_event_t*) {
    qcTarget[currentAssay][0].target = String(lv_textarea_get_text(ta_qc_target)).toFloat();
    qcTarget[currentAssay][0].sd = String(lv_textarea_get_text(ta_qc_sd)).toFloat();
    qcTarget[currentAssay][0].set = true;
    saveQC(); refreshQCScreen();
    lv_label_set_text(lbl_qc_info, "Level 1 target and SD saved");
    lv_obj_set_style_text_color(lbl_qc_info, COL_OK, 0);
  }, 144, 42, LV_ALIGN_TOP_LEFT, 14, 162, COL_SURFACE2, COL_ACCENT, &lv_font_montserrat_16, 12);
  makeBtnColored(scr_qc, "Set L2", [](lv_event_t*) {
    qcTarget[currentAssay][1].target = String(lv_textarea_get_text(ta_qc_target)).toFloat();
    qcTarget[currentAssay][1].sd = String(lv_textarea_get_text(ta_qc_sd)).toFloat();
    qcTarget[currentAssay][1].set = true;
    saveQC(); refreshQCScreen();
    lv_label_set_text(lbl_qc_info, "Level 2 target and SD saved");
    lv_obj_set_style_text_color(lbl_qc_info, COL_OK, 0);
  }, 144, 42, LV_ALIGN_TOP_LEFT, 168, 162, COL_SURFACE2, COL_ACCENT, &lv_font_montserrat_16, 12);
  makeBtnColored(scr_qc, "Set L3", [](lv_event_t*) {
    qcTarget[currentAssay][2].target = String(lv_textarea_get_text(ta_qc_target)).toFloat();
    qcTarget[currentAssay][2].sd = String(lv_textarea_get_text(ta_qc_sd)).toFloat();
    qcTarget[currentAssay][2].set = true;
    saveQC(); refreshQCScreen();
    lv_label_set_text(lbl_qc_info, "Level 3 target and SD saved");
    lv_obj_set_style_text_color(lbl_qc_info, COL_OK, 0);
  }, 144, 42, LV_ALIGN_TOP_LEFT, 322, 162, COL_SURFACE2, COL_ACCENT, &lv_font_montserrat_16, 12);

  // Run QC (primary buttons)
  makeBtnColored(scr_qc, "Run L1", [](lv_event_t*) { runQCCheck(0); },
                 144, 46, LV_ALIGN_TOP_LEFT, 14, 212, COL_PRIMARY, COL_ON_PRIMARY, &lv_font_montserrat_16, 12);
  makeBtnColored(scr_qc, "Run L2", [](lv_event_t*) { runQCCheck(1); },
                 144, 46, LV_ALIGN_TOP_LEFT, 168, 212, COL_PRIMARY, COL_ON_PRIMARY, &lv_font_montserrat_16, 12);
  makeBtnColored(scr_qc, "Run L3", [](lv_event_t*) { runQCCheck(2); },
                 144, 46, LV_ALIGN_TOP_LEFT, 322, 212, COL_PRIMARY, COL_ON_PRIMARY, &lv_font_montserrat_16, 12);

  qc_list = makeList(scr_qc, 452, 138, 0, 97);
  addBackButton(scr_qc, [](lv_event_t*) { hideKeyboard(kb_qc); refreshHome(); showScreen(scr_home); });

  kb_qc = lv_keyboard_create(scr_qc);
  styleKeyboard(kb_qc, LV_KEYBOARD_MODE_NUMBER);
  lv_obj_add_event_cb(kb_qc, onQcKbEvent, LV_EVENT_READY, NULL);
  lv_obj_add_event_cb(kb_qc, onQcKbEvent, LV_EVENT_CANCEL, NULL);
}

void buildLogScreen() {
  scr_log = lv_obj_create(NULL);
  styleScreen(scr_log);
  makeHeader(scr_log, "System Log", "Latest 20 result entries");
  log_list = makeList(scr_log, 452, 324, 0, 2);
  addBackButton(scr_log, [](lv_event_t*) { showScreen(scr_home); });
}

void buildResultScreen() {
  scr_result = lv_obj_create(NULL);
  styleScreen(scr_result);
  makeHeader(scr_result, "Result", "Sample measurement");

  lv_obj_t* card = makeCard(scr_result, 440, 240, LV_ALIGN_TOP_MID, 0, 94);
  lbl_result_assay = lv_label_create(card);
  lv_label_set_text(lbl_result_assay, "Assay");
  lv_obj_set_style_text_color(lbl_result_assay, COL_ACCENT, 0);
  lv_obj_set_style_text_font(lbl_result_assay, &lv_font_montserrat_20, 0);
  lv_obj_align(lbl_result_assay, LV_ALIGN_TOP_MID, 0, 0);

  lbl_result_value = lv_label_create(card);
  lv_label_set_text(lbl_result_value, "--");
  lv_obj_set_style_text_color(lbl_result_value, COL_TEXT, 0);
  lv_obj_set_style_text_font(lbl_result_value, &lv_font_montserrat_32, 0);
  lv_obj_align(lbl_result_value, LV_ALIGN_TOP_MID, 0, 52);

  lbl_result_unit = lv_label_create(card);
  lv_label_set_text(lbl_result_unit, "");
  lv_obj_set_style_text_color(lbl_result_unit, COL_MUTED, 0);
  lv_obj_set_style_text_font(lbl_result_unit, &lv_font_montserrat_16, 0);
  lv_obj_align(lbl_result_unit, LV_ALIGN_TOP_MID, 0, 108);

  lbl_result_range = lv_label_create(card);
  lv_label_set_text(lbl_result_range, "");
  lv_obj_set_style_text_color(lbl_result_range, COL_MUTED, 0);
  lv_obj_set_style_text_font(lbl_result_range, &lv_font_montserrat_12, 0);
  lv_obj_align(lbl_result_range, LV_ALIGN_TOP_MID, 0, 140);

  lbl_result_status = lv_label_create(card);
  lv_obj_set_style_text_font(lbl_result_status, &lv_font_montserrat_16, 0);
  lv_obj_set_style_radius(lbl_result_status, 16, 0);
  lv_obj_set_style_pad_hor(lbl_result_status, 22, 0);
  lv_obj_set_style_pad_ver(lbl_result_status, 6, 0);
  lv_obj_align(lbl_result_status, LV_ALIGN_BOTTOM_MID, 0, 0);
  setResultBadge(lbl_result_status, "OK");

  makeBtn(scr_result, "Done", [](lv_event_t*) { refreshHome(); showScreen(scr_home); },
          452, 52, LV_ALIGN_BOTTOM_MID, 0, -12);
}

void buildReportScreen() {
  scr_report = lv_obj_create(NULL);
  styleScreen(scr_report);
  makeHeader(scr_report, "Panel Report", "Latest panel run");
  report_list = makeList(scr_report, 452, 324, 0, 2);
  addBackButton(scr_report, [](lv_event_t*) { refreshHome(); showScreen(scr_home); });
}

void buildAnalysisScreen() {
  scr_analysis = lv_obj_create(NULL);
  styleScreen(scr_analysis);
  makeHeader(scr_analysis, "Analysis", "Live absorbance");
  lbl_analysis_countdown = lv_label_create(scr_analysis);
  lv_label_set_text(lbl_analysis_countdown, "Elapsed: 0 s");
  lv_obj_set_style_text_font(lbl_analysis_countdown, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_analysis_countdown, COL_MUTED, 0);
  lv_obj_align(lbl_analysis_countdown, LV_ALIGN_TOP_MID, 0, 70);
  lbl_analysis_assay = lv_label_create(scr_analysis);
  lv_label_set_text(lbl_analysis_assay, "Assay - nm");
  lv_obj_set_style_text_font(lbl_analysis_assay, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_analysis_assay, COL_TEXT, 0);
  lv_obj_align(lbl_analysis_assay, LV_ALIGN_TOP_MID, 0, 92);
  lv_obj_t* ycap = lv_label_create(scr_analysis);
  lv_label_set_text(ycap, "Abs x100");
  lv_obj_set_style_text_font(ycap, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(ycap, COL_MUTED, 0);
  lv_obj_align(ycap, LV_ALIGN_TOP_LEFT, 16, 100);
  analysis_chart = lv_chart_create(scr_analysis);
  lv_obj_set_size(analysis_chart, 452, 180);
  lv_obj_align(analysis_chart, LV_ALIGN_TOP_LEFT, 14, 118);
  lv_chart_set_type(analysis_chart, LV_CHART_TYPE_SCATTER);
  lv_chart_set_axis_range(analysis_chart, LV_CHART_AXIS_PRIMARY_X, 0, 120);
  lv_chart_set_axis_range(analysis_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 1000);
  lv_chart_set_point_count(analysis_chart, 16);
  analysis_series = lv_chart_add_series(analysis_chart, lv_color_hex(0xFFFFFF), LV_CHART_AXIS_PRIMARY_Y);
  lv_obj_t* xcap = lv_label_create(scr_analysis);
  lv_label_set_text(xcap, "Time (s)");
  lv_obj_set_style_text_font(xcap, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(xcap, COL_MUTED, 0);
  lv_obj_align(xcap, LV_ALIGN_TOP_MID, 0, 304);
  lbl_analysis_abs = lv_label_create(scr_analysis);
  lv_label_set_text(lbl_analysis_abs, "A = --");
  lv_obj_set_style_text_font(lbl_analysis_abs, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_analysis_abs, COL_TEXT, 0);
  lv_obj_align(lbl_analysis_abs, LV_ALIGN_TOP_MID, 0, 330);
}

// ============================================================
// 12. HTTP + BLE (unchanged)
// ============================================================
void handleStatus() {
  StaticJsonDocument<256> doc;
  doc["device"] = BLE_NAME;
  doc["status"] = "ready";
  doc["firmware"] = "6.0.0-standalone-4848s040";
  doc["blank"] = blankSet;
  doc["sd_card"] = sdReady;
  doc["touch"] = touchReady;
  doc["assay"] = ASSAYS[currentAssay].key;
  doc["patient_id"] = patientId;
  String out; serializeJson(doc, out);
  server.send(200, "application/json", out);
}
void handleCalculate() {
  uint16_t wl = 515;
  if (server.hasArg("wavelength")) wl = (uint16_t)server.arg("wavelength").toInt();
  float absVal = readAbsorbanceAt(wl);
  StaticJsonDocument<128> doc;
  doc["absorbance"] = serialized(String(absVal, 6));
  doc["wavelength"] = wl;
  doc["blank_set"] = blankSet;
  String out; serializeJson(doc, out);
  server.send(200, "application/json", out);
}
void handleSetBlank() {
  bool ok = performBlank();
  server.send(200, "application/json", ok ? "{\"success\":true}" : "{\"success\":false}");
}
void handleAssays() {
  StaticJsonDocument<2048> doc;
  JsonArray arr = doc.createNestedArray("assays");
  for (int i = 0; i < ASSAY_COUNT; i++) {
    JsonObject o = arr.createNestedObject();
    o["key"] = ASSAYS[i].key; o["name"] = ASSAYS[i].name;
    o["unit"] = ASSAYS[i].unit; o["range"] = ASSAYS[i].range;
    o["type"] = ASSAYS[i].type; o["calibrated"] = cal[i].calibrated;
  }
  String out; serializeJson(doc, out);
  server.send(200, "application/json", out);
}

String processBLECommand(const String& cmdIn) {
  String c = cmdIn;
  c.trim();
  if (c.startsWith("GET /status")) {
    return String("{\"status\":\"ready\",\"blank\":") +
           (blankSet ? "true" : "false") +
           ",\"assay\":\"" + ASSAYS[currentAssay].key +
           "\",\"patient\":\"" + patientId + "\"}";
  }
  if (c.startsWith("GET /calculate")) {
    int wl = 515;
    int idx = c.indexOf("wavelength=");
    if (idx >= 0) wl = c.substring(idx + 11).toInt();
    float absVal = readAbsorbanceAt(wl);
    return String("{\"absorbance\":") + String(absVal, 6) +
           ",\"wavelength\":" + String(wl) + "}";
  }
  if (c.startsWith("GET /setBlank")) {
    bool ok = performBlank();
    return String("{\"success\":") + (ok ? "true" : "false") +
           ",\"blank\":" + (blankSet ? "true" : "false") + "}";
  }
  if (c.startsWith("GET /assays")) {
    String out = "{\"assays\":[";
    for (int i = 0; i < ASSAY_COUNT; i++) {
      if (i) out += ",";
      out += "{\"key\":\"" + String(ASSAYS[i].key) +
             "\",\"name\":\"" + String(ASSAYS[i].name) + "\"}";
    }
    out += "]}";
    return out;
  }
  if (c.startsWith("PATIENT ")) {
    patientId = c.substring(8);
    refreshHome();
    return String("{\"patient\":\"") + patientId + "\"}";
  }
  if (c.startsWith("ASSAY ")) {
    String key = c.substring(6);
    for (int i = 0; i < ASSAY_COUNT; i++) {
      if (key == ASSAYS[i].key) {
        currentAssay = i;
        refreshHome();
        return String("{\"assay\":\"") + key + "\"}";
      }
    }
    return "{\"error\":\"unknown assay\"}";
  }
  if (c.equalsIgnoreCase("MEASURE")) {
    String st; float v = measureAssay(currentAssay, st);
    logResult(patientId, ASSAYS[currentAssay].key, v, ASSAYS[currentAssay].unit, st.c_str());
    return String("{\"assay\":\"") + ASSAYS[currentAssay].key +
           "\",\"result\":" + String(v, 4) +
           ",\"unit\":\"" + ASSAYS[currentAssay].unit +
           "\",\"status\":\"" + st + "\"}";
  }
  if (c.equalsIgnoreCase("RUN_PANEL")) {
    PanelRun run;
    run.patientId = patientId;
    run.panelName = "BLE";
    run.ts = millis();
    for (int idx : currentPanel) {
      String st; float v = measureAssay(idx, st);
      run.items.push_back({idx, v, st});
    }
    lastPanelRun = run;
    saveReport(run);
    return String("{\"panel_items\":") + String((int)run.items.size()) + "}";
  }
  if (c.equalsIgnoreCase("QC_L1")) { runQCCheck(0); return "{\"qc\":\"done\"}"; }
  if (c.equalsIgnoreCase("QC_L2")) { runQCCheck(1); return "{\"qc\":\"done\"}"; }
  if (c.equalsIgnoreCase("QC_L3")) { runQCCheck(2); return "{\"qc\":\"done\"}"; }
  return "{\"error\":\"unknown command\"}";
}

class MyBLEServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) override { bleConnected = true; }
  void onDisconnect(BLEServer* pServer) override {
    bleConnected = false; pServer->getAdvertising()->start();
  }
};
class MyBLERxCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pChar) override {
    String v = pChar->getValue();
    if (v.length() > 0) {
      Serial.print("[BLE RX] "); Serial.println(v);
      String resp = processBLECommand(v);
      if (bleTxChar) {
        bleTxChar->setValue(resp.c_str());
        bleTxChar->notify();
      }
    }
  }
};
void initBLE() {
  BLEDevice::init(BLE_NAME);
  bleServer = BLEDevice::createServer();
  bleServer->setCallbacks(new MyBLEServerCallbacks());
  BLEService* service = bleServer->createService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
  bleTxChar = service->createCharacteristic("6E400003-B5A3-F393-E0A9-E50E24DCCA9E",
      BLECharacteristic::PROPERTY_NOTIFY);
  bleTxChar->addDescriptor(new BLE2902());
  bleRxChar = service->createCharacteristic("6E400002-B5A3-F393-E0A9-E50E24DCCA9E",
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  bleRxChar->setCallbacks(new MyBLERxCallbacks());
  service->start();
  bleServer->getAdvertising()->addServiceUUID(service->getUUID());
  bleServer->getAdvertising()->start();
}

// ============================================================
// 13. SETUP + LOOP (v9)
// ============================================================
void setup() {
  Serial0.begin(115200);
  Serial0.println("[BOOT] start");
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Belema Chemistry Analyzer v6.0 Standalone (LVGL v9.6) ===");
  initDisplay();
  Serial0.println("[BOOT] display init done");
  sdReady = initSD();
  Serial0.printf("[BOOT] sdReady=%d\n", sdReady);
  loadCalibration();
  Serial0.printf("[BOOT] blankSet=%d blankRaw[8]=%.0f sdReady=%d\n",
                 blankSet ? 1 : 0, blankRaw[8], sdReady ? 1 : 0);
  for (int i = 0; i < ASSAY_COUNT; i++) {
    if (strcmp(ASSAYS[i].key, "creatinine") == 0 || strcmp(ASSAYS[i].key, "co2") == 0)
      Serial0.printf("[CAL] boot %s calibrated=%d stdDA=%.4f stdAct=%.1f\n",
                     ASSAYS[i].key, cal[i].calibrated ? 1 : 0,
                     cal[i].stdDeltaA, cal[i].stdActivity);
  }
  loadQC();
  graphLoad();
  sensorReady = initSensor();
  if (!sensorReady)
    Serial0.println("[BOOT] sensor init FAILED");
  else
    Serial0.println("[BOOT] sensor init done");
  buildHomeScreen();
  buildAssayScreen();
  buildPatientScreen();
  buildPanelScreen();
  buildCalScreen();
  buildQCScreen();
  buildLogScreen();
  buildResultScreen();
  buildReportScreen();
  buildAnalysisScreen();
  refreshHome();
  showScreen(scr_home);
  Serial0.println("[BOOT] UI built");

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial0.println("[BOOT] WiFi AP up");
  Serial.printf("[WiFi] AP: %s IP: %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  server.on("/status",      HTTP_GET, handleStatus);
  server.on("/calculate",   HTTP_GET, handleCalculate);
  server.on("/setBlank",    HTTP_GET, handleSetBlank);
  server.on("/assays",      HTTP_GET, handleAssays);
  server.begin();
  Serial0.println("[BOOT] WebServer up");
  initBLE();
  Serial0.println("[BOOT] BLE up - READY");
  Serial.println("[SYSTEM] Ready");
}

void loop() {
  static uint32_t lastTick = 0;
  uint32_t now = millis();
  if (now != lastTick) {
    lv_tick_inc(now - lastTick);
    lastTick = now;
  }
  server.handleClient();
  lv_timer_handler();
  delay(5);
}