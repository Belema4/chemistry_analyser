/*
 * Chemistry Analyzer — FULL STANDALONE FIRMWARE v7.0 (LVGL v9.6)
 * Target: Guition ESP32-4848S040C (ESP32-S3, ST7701S 480x480 RGB, GT911 touch)
 *
 * LVGL v9.6 migration notes:
 *   - lv_display_t + lv_display_create + lv_display_set_flush_cb + lv_display_set_buffers
 *   - lv_indev_create + lv_indev_set_type + lv_indev_set_read_cb
 *   - lv_draw_buf_t / LV_COLOR_FORMAT_RGB565
 *   - lv_chart_set_axis_range() instead of lv_chart_set_range()
 *   - Flush signature uses uint8_t* px_map
 *
 * Libraries:
 *   Adafruit AS7343, ArduinoJson 6.x, lvgl 9.6.x, Arduino_GFX_Library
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
#include <math.h>
#include <Preferences.h>

// ============================================================
// 1. PINS — Guition ESP32-4848S040C
// ============================================================
#define SENSOR_SDA_PIN    2
#define SENSOR_SCL_PIN    1

#define SD_CS_PIN         33
#define SD_MOSI_PIN       25
#define SD_MISO_PIN       26
#define SD_SCK_PIN        27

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

const char* AP_SSID     = "Chemistry Analyzer";
const char* AP_PASSWORD = "analyzer123";
const char* BLE_NAME    = "Chemistry Analyzer";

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

BLEServer*         bleServer = nullptr;
BLECharacteristic* bleTxChar = nullptr;
BLECharacteristic* bleRxChar = nullptr;
bool bleConnected = false;

bool sdReady = false;
Arduino_GFX *gfx = nullptr;

// LVGL v9 display + input + buffers
lv_display_t *lv_disp = nullptr;
lv_indev_t   *lv_touch = nullptr;
static lv_color_t lv_buf1[480 * 40];
static lv_color_t lv_buf2[480 * 40];

TwoWire *touchWire = nullptr;
uint8_t gt911Addr = 0;
bool touchReady = false;

// ============================================================
// 3. ASSAYS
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
  {"sodium",      "Sodium",         "mmol/L", "135 - 145",   415, "endpoint", 3.8, 140.0, 0, 0, 0, 0, false, nullptr, 0},
  {"potassium",   "Potassium",      "mmol/L", "3.5 - 5.5",   425, "endpoint", 5.8, 5.0,   0, 0, 0, 0, false, nullptr, 0},
  {"chloride",    "Chloride",       "mmol/L", "98 - 107",    450, "endpoint", 4.5, 105.0, 0, 0, 0, 0, false, nullptr, 0},
  {"bicarbonate", "Bicarbonate",    "mmol/L", "22 - 28",     475, "endpoint", 2.8, 25.0,  0, 0, 0, 0, false, nullptr, 0},
  {"calcium",     "Calcium",        "mmol/L", "2.2 - 2.5",   515, "endpoint", 4.2, 2.5,   0, 0, 0, 0, false, nullptr, 0},
  {"magnesium",   "Magnesium",      "mmol/L", "0.75 - 0.95", 550, "endpoint", 3.2, 0.85,  0, 0, 0, 0, false, nullptr, 0},
  {"phosphate",   "Phosphate",      "mmol/L", "0.8 - 1.45",  550, "endpoint", 2.5, 1.2,   0, 0, 0, 0, false, nullptr, 0},
  {"creatinine",  "Creatinine",     "umol/L", "60 - 110",    515, "kinetic",  0, 0,     0, 0, 0, 30, false, nullptr, 0},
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

// Kinetic state machine
enum KineticState { K_IDLE, K_WAIT1, K_WAIT2, K_DONE };
KineticState kState = K_IDLE;
uint32_t kStartMs = 0;
uint32_t kNextDeadline = 0;
float kFirstAbs = 0;
float kSecondAbs = 0;
int   kAssayIdx = 0;
bool  kQCMode = false;
int   kQCLevel = 0;
std::vector<float> kSeries;

// Editable kinetic read timing (seconds): first/second read offsets per assay.
// Defaults: creatinine 30/120 (reads at 30 s and 2 min); co2 0/120;
// other kinetics 0/kineticIntervalS. Persisted in Preferences namespace
// "timing", keyed by assay key ("<key>_a" / "<key>_b"). Edited via the
// Timing window (buildTimingScreen); both kinetic paths use these values.
int kinT1[ASSAY_COUNT];
int kinT2[ASSAY_COUNT];

// UI
lv_obj_t *scr_home, *scr_assay, *scr_patient, *scr_cal, *scr_result, *scr_qc,
         *scr_log, *scr_panel, *scr_report;
lv_obj_t *lbl_home_assay, *lbl_home_patient, *lbl_home_status;
lv_obj_t *lbl_result_value, *lbl_result_status, *lbl_result_assay, *lbl_result_unit;
lv_obj_t *lbl_cal_info, *lbl_qc_info;
lv_obj_t *assay_list, *panel_list, *qc_list, *log_list, *report_list;
lv_obj_t *ta_patient, *ta_qc_target, *ta_qc_sd;
lv_obj_t *scr_timing, *ta_t1, *ta_t2, *lbl_timing_info, *kb_timing;
int timingSel = 0;
lv_obj_t *chart_result = nullptr;
lv_chart_series_t *chart_ser = nullptr;
lv_obj_t *lbl_countdown = nullptr;
lv_timer_t *kineticTimer = nullptr;

// ============================================================
// 4. SENSOR + MATH
// ============================================================
bool initSensor() {
  Wire.begin(SENSOR_SDA_PIN, SENSOR_SCL_PIN);
  if (!as7343.begin()) return false;
  as7343.setGain(AS7343_GAIN_256X);
  as7343.setATIME(29);
  as7343.setASTEP(599);
  return true;
}
void readAllChannels(uint16_t out[18]) {
  as7343.startMeasurement();
  unsigned long t0 = millis();
  while (!as7343.dataReady() && millis() - t0 < 500) delay(1);
  as7343.readAllChannels(out);
}
float rawToAbsorbance(uint16_t raw, uint8_t ch) {
  if (!blankSet) return 0.0f;
  float r = (float)raw, b = blankRaw[ch];
  if (b <= 1.0f || r <= 1.0f) return 0.0f;
  float a = -log10f(r / b);
  return (a < 0.0f) ? 0.0f : a;
}
int wavelengthToChannel(uint16_t wl) {
  int best = 0; uint16_t diff = 65535;
  for (int i = 0; i < 12; i++) {
    uint16_t d = abs((int)WAVELENGTHS[i] - (int)wl);
    if (d < diff) { diff = d; best = i; }
  }
  return best;
}
float readAbsorbanceAt(uint16_t wl) {
  uint16_t raw[18]; readAllChannels(raw);
  int ch = wavelengthToChannel(wl);
  return rawToAbsorbance(raw[ch], ch);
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
  if (!c.calibrated || c.stdDeltaA <= 0 || c.stdActivity <= 0) return 0;
  return (deltaASample / c.stdDeltaA) * c.stdActivity;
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
float sanitize(float v) {
  if (!isfinite(v)) return 0.0f;
  return v;
}

// ============================================================
// 5. STORAGE
// ============================================================
bool initSD() {
  SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  if (!SD.begin(SD_CS_PIN)) return false;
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
        for (JsonArray item : lo["data"]) {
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
// 6. WESTGARD
// ============================================================
struct WestgardResult { bool reject; bool warning; String rules; };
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
// 7. TOUCH (GT911) + DISPLAY (LVGL v9.6)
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
  delay(50);
  touchWire->beginTransmission(GT911_ADDR_1);
  if (touchWire->endTransmission() == 0) gt911Addr = GT911_ADDR_1;
  else {
    touchWire->beginTransmission(GT911_ADDR_2);
    if (touchWire->endTransmission() == 0) gt911Addr = GT911_ADDR_2;
    else return false;
  }
  touchReady = true;
  return true;
}

void readTouch(lv_indev_t *indev, lv_indev_data_t *data) {
  static int16_t lastX = 0, lastY = 0;
  if (!touchReady) { data->state = LV_INDEV_STATE_RELEASED; return; }
  uint8_t status = 0;
  if (!gt911ReadReg(0x814E, &status, 1)) { data->state = LV_INDEV_STATE_RELEASED; return; }
  if (status & 0x80) {
    uint8_t points = status & 0x0F;
    if (points > 0) {
      uint8_t buf[8];
      if (gt911ReadReg(0x8150, buf, 8)) {
        lastX = (uint16_t)(buf[2] << 8) | buf[1];
        lastY = (uint16_t)(buf[4] << 8) | buf[3];
        data->point.x = lastX; data->point.y = lastY;
        data->state = LV_INDEV_STATE_PRESSED;
      }
    } else {
      data->state = LV_INDEV_STATE_RELEASED;
      data->point.x = lastX; data->point.y = lastY;
    }
    gt911WriteReg(0x814E, 0);
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
    data->point.x = lastX; data->point.y = lastY;
  }
}

static void lvgl_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
  uint32_t w = lv_area_get_width(area);
  uint32_t h = lv_area_get_height(area);
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t*)px_map, w, h);
  lv_display_flush_ready(disp);
}

void initDisplay() {
  Arduino_ESP32RGBPanel *bus = new Arduino_ESP32RGBPanel(
    LCD_CS_PIN, LCD_SCK_PIN, LCD_SDA_PIN,
    LCD_DE_PIN, LCD_VSYNC_PIN, LCD_HSYNC_PIN, LCD_PCLK_PIN,
    11, 12, 13, 14, 0,
    8, 20, 3, 46, 9, 10,
    4, 5, 6, 7, 15,
    1, 1, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0);
  gfx = new Arduino_ST7701_RGBPanel(
    bus, GFX_NOT_DEFINED, 0, true, 480, 480,
    0, 0, 480, 480, GFX_NOT_DEFINED, 0, 0, 0, 0, 0, 0, 0,
    8, 10, 20, 8, 10, 10,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
  gfx->begin();
  pinMode(LCD_BL_PIN, OUTPUT);
  digitalWrite(LCD_BL_PIN, HIGH);
  gfx->fillScreen(BLACK);

  lv_init();

  lv_disp = lv_display_create(480, 480);
  lv_display_set_color_format(lv_disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(lv_disp, lvgl_flush);
  lv_display_set_buffers(lv_disp, lv_buf1, lv_buf2,
                         sizeof(lv_buf1), LV_DISPLAY_RENDER_MODE_PARTIAL);

  if (initTouch()) {
    lv_touch = lv_indev_create();
    lv_indev_set_type(lv_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(lv_touch, readTouch);
  }
}

// ============================================================
// 8. UI HELPERS
// ============================================================
void showScreen(lv_obj_t* scr) { lv_scr_load(scr); }

lv_obj_t* makeBtn(lv_obj_t* parent, const char* text, lv_event_cb_t cb,
                  int w, int h, lv_align_t align, int x, int y) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_size(b, w, h);
  lv_obj_align(b, align, x, y);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}
lv_obj_t* makeList(lv_obj_t* parent, int w, int h, int x, int y) {
  lv_obj_t* list = lv_list_create(parent);
  lv_obj_set_size(list, w, h);
  lv_obj_align(list, LV_ALIGN_CENTER, x, y);
  return list;
}
void clearList(lv_obj_t* list) { lv_obj_clean(list); }

// ============================================================
// 9. NON-BLOCKING KINETIC + CHART
// ============================================================
void timingDefaults() {
  for (int i = 0; i < ASSAY_COUNT; i++) {
    const AssayDef& a = ASSAYS[i];
    if (strcmp(a.key, "creatinine") == 0)    { kinT1[i] = 30; kinT2[i] = 120; }
    else if (strcmp(a.key, "co2") == 0)      { kinT1[i] = 0;  kinT2[i] = 120; }
    else if (strcmp(a.type, "kinetic") == 0) { kinT1[i] = 0;  kinT2[i] = a.kineticIntervalS > 0 ? a.kineticIntervalS : 60; }
    else                                     { kinT1[i] = 0;  kinT2[i] = 60; }
  }
}
void timingLoad() {
  timingDefaults();
  Preferences prefs;
  if (!prefs.begin("timing", true)) return;
  for (int i = 0; i < ASSAY_COUNT; i++) {
    String ka = String(ASSAYS[i].key) + "_a";
    String kb = String(ASSAYS[i].key) + "_b";
    int t1 = prefs.getInt(ka.c_str(), kinT1[i]);
    int t2 = prefs.getInt(kb.c_str(), kinT2[i]);
    if (t1 >= 0 && t2 > t1 && t2 <= 600) { kinT1[i] = t1; kinT2[i] = t2; }
  }
  prefs.end();
}
void timingSaveOne(int idx) {
  Preferences prefs;
  if (!prefs.begin("timing", false)) return;
  String ka = String(ASSAYS[idx].key) + "_a";
  String kb = String(ASSAYS[idx].key) + "_b";
  prefs.putInt(ka.c_str(), kinT1[idx]);
  prefs.putInt(kb.c_str(), kinT2[idx]);
  prefs.end();
}

void updateChart(float val) {
  kSeries.push_back(val);
  if (kSeries.size() > 32) kSeries.erase(kSeries.begin());
  if (chart_result && chart_ser) {
    lv_chart_set_all_value(chart_result, chart_ser, LV_CHART_POINT_NONE);
    for (size_t i = 0; i < kSeries.size(); i++) {
      lv_chart_set_value_by_id(chart_result, chart_ser, i,
                               (int32_t)(kSeries[i] * 100));
    }
    lv_chart_refresh(chart_result);
  }
}

void uiDelay(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    lv_timer_handler();
    server.handleClient();
    delay(5);
  }
}

void kineticTick(lv_timer_t *t) {
  if (kState == K_IDLE || kState == K_DONE) return;
  uint32_t now = millis();
  int32_t remainMs = (int32_t)(kNextDeadline - now);
  if (remainMs < 0) remainMs = 0;

  char buf[64];
  snprintf(buf, sizeof(buf), "Next read in %02d:%02d",
           (int)(remainMs / 60000), (int)((remainMs / 1000) % 60));
  if (lbl_countdown) lv_label_set_text(lbl_countdown, buf);

  static uint32_t lastSample = 0;
  if (now - lastSample >= 2000) {
    lastSample = now;
    float a = sanitize(readAbsorbanceAt(ASSAYS[kAssayIdx].wavelength));
    updateChart(a);
  }

  if (remainMs > 0) return;

  const AssayDef& a = ASSAYS[kAssayIdx];
  float cur = sanitize(readAbsorbanceAt(a.wavelength));

  if (kState == K_WAIT1) {
    kFirstAbs = cur;
    kSeries.clear();
    updateChart(cur);
    kNextDeadline = kStartMs + (uint32_t)kinT2[kAssayIdx] * 1000;
    kState = K_WAIT2;
  } else if (kState == K_WAIT2) {
    kSecondAbs = cur;
    updateChart(cur);

    float deltaA = kSecondAbs - kFirstAbs;
    float result = 0;
    if (strcmp(a.key, "creatinine") == 0 || strcmp(a.key, "co2") == 0) {
      result = calculateKineticRatio(kAssayIdx, deltaA);
    } else {
      int interval = kinT2[kAssayIdx] - kinT1[kAssayIdx];
      if (interval <= 0) interval = 60;
      result = calculateKineticFactor(kAssayIdx, deltaA, interval);
    }
    result = sanitize(result);

    if (kQCMode) {
      QCEntry e;
      e.value = result;
      e.target = qcTarget[kAssayIdx][kQCLevel].target;
      e.sd = qcTarget[kAssayIdx][kQCLevel].sd;
      WestgardResult wg = evalWestgard(kAssayIdx, kQCLevel, result);
      e.pass = !wg.reject;
      e.ts = millis();
      qcData[kAssayIdx][kQCLevel].push_back(e);
      saveQC();
      String msg = String("QC L") + (kQCLevel + 1) + " = " + String(result, 2) +
                   (wg.reject ? " REJECT " : " OK ");
      if (wg.rules.length() > 0) msg += wg.rules;
      if (lbl_qc_info) lv_label_set_text(lbl_qc_info, msg.c_str());
      refreshQCList();
    } else {
      String st = determineStatus(a.range, result);
      if (lbl_result_value) lv_label_set_text_fmt(lbl_result_value, "%.2f", result);
      if (lbl_result_unit) lv_label_set_text_fmt(lbl_result_unit, "%s", a.unit);
      if (lbl_result_status) lv_label_set_text_fmt(lbl_result_status, "%s", st.c_str());
      if (lbl_countdown) lv_label_set_text(lbl_countdown, "Complete");
      logResult(patientId, a.key, result, a.unit, st.c_str());
    }

    kState = K_DONE;
    if (kineticTimer) { lv_timer_del(kineticTimer); kineticTimer = nullptr; }
  }
}

void startKinetic(int idx, bool qcMode, int qcLevel) {
  const AssayDef& a = ASSAYS[idx];
  kAssayIdx = idx;
  kQCMode = qcMode;
  kQCLevel = qcLevel;
  kStartMs = millis();
  kSeries.clear();
  if (chart_result && chart_ser) {
    lv_chart_set_all_value(chart_result, chart_ser, LV_CHART_POINT_NONE);
    lv_chart_refresh(chart_result);
  }

  // First timed read at kinT1[idx] seconds (0 = on first tick). The 2 s
  // chart sampling in kineticTick still plots from t=0.
  kNextDeadline = kStartMs + (uint32_t)kinT1[idx] * 1000;
  kState = K_WAIT1;
  if (kineticTimer) lv_timer_del(kineticTimer);
  kineticTimer = lv_timer_create(kineticTick, 500, NULL);
}

// ============================================================
// 10. ACTIONS
// ============================================================
void performBlank() {
  uint16_t raw[18]; readAllChannels(raw);
  for (int i = 0; i < 18; i++) blankRaw[i] = (float)raw[i];
  blankSet = true;
  saveCalibration();
}
void performStandardCalibration() {
  const AssayDef& a = ASSAYS[currentAssay];
  if (strcmp(a.type, "endpoint") == 0) {
    float absVal = sanitize(readAbsorbanceAt(a.wavelength));
    cal[currentAssay].stdAbs = absVal;
    cal[currentAssay].stdConc = a.stdConc;
    cal[currentAssay].calibrated = true;
    saveCalibration();
  } else if (strcmp(a.type, "kinetic") == 0) {
    uiDelay((uint32_t)kinT1[currentAssay] * 1000);
    float a1 = sanitize(readAbsorbanceAt(a.wavelength));
    uiDelay((uint32_t)(kinT2[currentAssay] - kinT1[currentAssay]) * 1000);
    float a2 = sanitize(readAbsorbanceAt(a.wavelength));
    cal[currentAssay].stdDeltaA = a2 - a1;
    cal[currentAssay].stdActivity = a.stdActivity;
    cal[currentAssay].kineticFactor = a.kineticFactor;
    cal[currentAssay].calibrated = true;
    saveCalibration();
  }
}
float measureAssay(int idx, String& statusOut) {
  const AssayDef& a = ASSAYS[idx];
  float result = 0;
  if (strcmp(a.type, "endpoint") == 0) {
    float absVal = sanitize(readAbsorbanceAt(a.wavelength));
    result = sanitize(calculateEndpoint(idx, absVal, 0));
  } else if (strcmp(a.type, "kinetic") == 0) {
    uiDelay((uint32_t)kinT1[idx] * 1000);
    float a1 = sanitize(readAbsorbanceAt(a.wavelength));
    uiDelay((uint32_t)(kinT2[idx] - kinT1[idx]) * 1000);
    float a2 = sanitize(readAbsorbanceAt(a.wavelength));
    float deltaA = a2 - a1;
    if (strcmp(a.key, "creatinine") == 0 || strcmp(a.key, "co2") == 0) {
      result = calculateKineticRatio(idx, deltaA);
    } else {
      int interval = kinT2[idx] - kinT1[idx];
      result = calculateKineticFactor(idx, deltaA, interval > 0 ? interval : 60);
    }
    result = sanitize(result);
  }
  statusOut = determineStatus(a.range, result);
  return result;
}

void runQCCheck(int level) {
  const AssayDef& a = ASSAYS[currentAssay];
  if (strcmp(a.type, "kinetic") == 0) {
    lv_label_set_text(lbl_result_assay, a.name);
    lv_label_set_text(lbl_result_value, "--");
    lv_label_set_text_fmt(lbl_result_unit, "%s", a.unit);
    lv_label_set_text(lbl_result_status, "");
    lv_label_set_text(lbl_countdown, "QC running...");
    showScreen(scr_result);
    startKinetic(currentAssay, true, level);
  } else {
    String status;
    float v = measureAssay(currentAssay, status);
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
    refreshQCList();
  }
}

// ============================================================
// 11. SCREEN REFRESH + BUILDERS
// ============================================================
void refreshHome() {
  const AssayDef& a = ASSAYS[currentAssay];
  lv_label_set_text_fmt(lbl_home_assay, "Assay: %s", a.name);
  if (patientId.length() > 0)
    lv_label_set_text_fmt(lbl_home_patient, "Patient: %s", patientId.c_str());
  else
    lv_label_set_text(lbl_home_patient, "Patient: (none)");
  lv_label_set_text_fmt(lbl_home_status, "Blank: %s | SD: %s | Panel: %d",
                        blankSet ? "OK" : "NO", sdReady ? "OK" : "NO",
                        (int)currentPanel.size());
}

void refreshAssayList() {
  clearList(assay_list);
  for (int i = 0; i < ASSAY_COUNT; i++) {
    lv_obj_t* btn = lv_list_add_btn(assay_list, NULL, ASSAYS[i].name);
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      currentAssay = idx;
      refreshHome();
      showScreen(scr_home);
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}

void refreshPanelList() {
  clearList(panel_list);
  lv_list_add_text(panel_list, "Panel (tap to remove)");
  for (size_t k = 0; k < currentPanel.size(); k++) {
    int idx = currentPanel[k];
    lv_obj_t* btn = lv_list_add_btn(panel_list, NULL, ASSAYS[idx].name);
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
      int pos = (int)(intptr_t)lv_event_get_user_data(e);
      if (pos < (int)currentPanel.size()) {
        currentPanel.erase(currentPanel.begin() + pos);
        refreshPanelList();
        refreshHome();
      }
    }, LV_EVENT_CLICKED, (void*)(intptr_t)k);
  }
  lv_list_add_text(panel_list, "Add assays");
  for (int i = 0; i < ASSAY_COUNT; i++) {
    lv_obj_t* btn = lv_list_add_btn(panel_list, NULL, ASSAYS[i].name);
    lv_obj_add_event_cb(btn, [](lv_event_t* e) {
      int idx = (int)(intptr_t)lv_event_get_user_data(e);
      currentPanel.push_back(idx);
      refreshPanelList();
      refreshHome();
    }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}

void refreshQCList() {
  clearList(qc_list);
  lv_list_add_text(qc_list, "Recent QC entries");
  for (int l = 0; l < 3; l++) {
    auto& v = qcData[currentAssay][l];
    int start = maxst_add_btn(qc_list, NULL, buf);
      if (!e.pass) {
        lv_obj_set_style_bg_color(item, lv_palette_main(LV_PALETTE_RED), 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_30, 0);
      }
    }
  }
}

void refreshQCScreen() {
  String txt = String(ASSAYS[currentAssay].name) + " | ";
  for (int l = 0; l < 3; l++) {
    txt += String("L") + (l + 1) + "=" + String(qcData[currentAssay][l].size()) + " ";
  }
  lv_label_set_text(lbl_qc_info, txt.c_str());
  refreshQCList();
}

void refreshLogList() {
  clearList(log_list);
  if (!sdReady) { lv_list_add_text(log_list, "SD not ready"); return; }
  File f = SD.open(LOG_FILE, FILE_READ);
  if (!f) { lv_list_add_text(log_list, "No log"); return; }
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
    lv_list_add_text(log_list, lines[i].c_str());
  }
}

void refreshReportList() {
  clearList(report_list);
  lv_list_add_text(report_list, (String("Patient: ") + lastPanelRun.patientId).c_str());
  lv_list_add_text(report_list, (String("Panel: ") + lastPanelRun.panelName).c_str());
  for (const auto& it : lastPanelRun.items) {
    const AssayDef& a = ASSAYS[it.assayIdx];
    char buf[128];
    snprintf(buf, sizeof(buf), "%s: %.2f %s  [%s]",
             a.name, it.value, a.unit, it.status.c_str());
    lv_obj_t* item = lv_list_add_btn(report_list, NULL, buf);
    if (it.status == "LOW") lv_obj_set_style_text_color(item, lv_palette_main(LV_PALETTE_BLUE), 0);
    else if (it.status == "HIGH") lv_obj_set_style_text_color(item, lv_palette_main(LV_PALETTE_RED), 0);
  }
}

// ---------- Screen builders ----------
void buildHomeScreen() {
  scr_home = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_home);
  lv_label_set_text(title, "Chemistry Analyzer");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  lbl_home_assay = lv_label_create(scr_home);
  lv_obj_align(lbl_home_assay, LV_ALIGN_TOP_LEFT, 20, 60);
  lbl_home_patient = lv_label_create(scr_home);
  lv_obj_align(lbl_home_patient, LV_ALIGN_TOP_LEFT, 20, 90);
  lbl_home_status = lv_label_create(scr_home);
  lv_obj_align(lbl_home_status, LV_ALIGN_TOP_LEFT, 20, 120);

  makeBtn(scr_home, "Assay",   [](lv_event_t*) { refreshAssayList(); showScreen(scr_assay); },
          120, 60, LV_ALIGN_CENTER, -160, -100);
  makeBtn(scr_home, "Patient", [](lv_event_t*) { showScreen(scr_patient); },
          120, 60, LV_ALIGN_CENTER, -30, -100);
  makeBtn(scr_home, "Panel",   [](lv_event_t*) { refreshPanelList(); showScreen(scr_panel); },
          120, 60, LV_ALIGN_CENTER, 100, -100);
  makeBtn(scr_home, "Calib",   [](lv_event_t*) { showScreen(scr_cal); },
          120, 60, LV_ALIGN_CENTER, -160, -20);
  makeBtn(scr_home, "QC",      [](lv_event_t*) { refreshQCScreen(); showScreen(scr_qc); },
          120, 60, LV_ALIGN_CENTER, -30, -20);
  makeBtn(scr_home, "Log",     [](lv_event_t*) { refreshLogList(); showScreen(scr_log); },
          120, 60, LV_ALIGN_CENTER, 100, -20);

  makeBtn(scr_home, "Blank",   [](lv_event_t*) { performBlank(); refreshHome(); },
          130, 80, LV_ALIGN_BOTTOM_LEFT, 20, -20);
  makeBtn(scr_home, "Standard",[](lv_event_t*) { performStandardCalibration(); refreshHome(); },
          130, 80, LV_ALIGN_BOTTOM_MID, -70, -20);
  makeBtn(scr_home, "Sample",  [](lv_event_t*) {
    const AssayDef& a = ASSAYS[currentAssay];
    lv_label_set_text_fmt(lbl_result_assay, "%s", a.name);
    lv_label_set_text(lbl_result_value, "--");
    lv_label_set_text_fmt(lbl_result_unit, "%s", a.unit);
    lv_label_set_text(lbl_result_status, "");
    lv_label_set_text(lbl_countdown, "Starting...");
    showScreen(scr_result);

    if (strcmp(a.type, "kinetic") == 0) {
      startKinetic(currentAssay, false, 0);
    } else {
      float absVal = sanitize(readAbsorbanceAt(a.wavelength));
      float v = sanitize(calculateEndpoint(currentAssay, absVal, 0));
      String st = determineStatus(a.range, v);
      kSeries.clear();
      updateChart(absVal);
      lv_label_set_text_fmt(lbl_result_value, "%.2f", v);
      lv_label_set_text_fmt(lbl_result_status, "%s", st.c_str());
      lv_label_set_text(lbl_countdown, "Complete");
      logResult(patientId, a.key, v, a.unit, st.c_str());
    }
  }, 130, 80, LV_ALIGN_BOTTOM_MID, 70, -20);
  makeBtn(scr_home, "RunPanel", [](lv_event_t*) {
    if (currentPanel.empty()) return;
    PanelRun run;
    run.patientId = patientId;
    run.panelName = "Panel";
    run.ts = millis();
    for (int idx : currentPanel) {
      String st; float v = measureAssay(idx, st);
      run.items.push_back({idx, v, st});
    }
    lastPanelRun = run;
    saveReport(run);
    refreshReportList();
    showScreen(scr_report);
  }, 130, 80, LV_ALIGN_BOTTOM_RIGHT, -20, -20);
}

void buildAssayScreen() {
  scr_assay = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_assay);
  lv_label_set_text(title, "Select Assay");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  assay_list = makeList(scr_assay, 460, 380, 0, 20);
  makeBtn(scr_assay, "Back", [](lv_event_t*) { showScreen(scr_home); },
          100, 50, LV_ALIGN_BOTTOM_LEFT, 10, -10);
}

void buildPatientScreen() {
  scr_patient = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_patient);
  lv_label_set_text(title, "Patient ID");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  ta_patient = lv_textarea_create(scr_patient);
  lv_obj_set_size(ta_patient, 400, 60);
  lv_obj_align(ta_patient, LV_ALIGN_CENTER, 0, -60);
  lv_textarea_set_one_line(ta_patient, true);
  makeBtn(scr_patient, "Save", [](lv_event_t*) {
    patientId = lv_textarea_get_text(ta_patient);
    refreshHome(); showScreen(scr_home);
  }, 130, 60, LV_ALIGN_CENTER, 0, 40);
  makeBtn(scr_patient, "Cancel", [](lv_event_t*) { showScreen(scr_home); },
          130, 60, LV_ALIGN_BOTTOM_MID, 0, -20);
}

void buildPanelScreen() {
  scr_panel = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_panel);
  lv_label_set_text(title, "Panel Builder");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  panel_list = makeList(scr_panel, 460, 380, 0, 20);
  makeBtn(scr_panel, "Back", [](lv_event_t*) { showScreen(scr_home); },
          100, 50, LV_ALIGN_BOTTOM_LEFT, 10, -10);
}

void buildCalScreen() {
  scr_cal = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_cal);
  lv_label_set_text(title, "Calibration");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  lbl_cal_info = lv_label_create(scr_cal);
  lv_obj_align(lbl_cal_info, LV_ALIGN_CENTER, 0, -80);
  makeBtn(scr_cal, "Blank",    [](lv_event_t*) {
    performBlank();
    lv_label_set_text(lbl_cal_info, "Blank captured");
  }, 160, 70, LV_ALIGN_CENTER, -90, 20);
  makeBtn(scr_cal, "Standard", [](lv_event_t*) {
    performStandardCalibration();
    lv_label_set_text(lbl_cal_info, "Standard calibrated");
  }, 160, 70, LV_ALIGN_CENTER, 90, 20);
  makeBtn(scr_cal, "Timing", [](lv_event_t*) {
    timingRefreshFields();
    showScreen(scr_timing);
  }, 160, 60, LV_ALIGN_CENTER, 0, 115);
  makeBtn(scr_cal, "Back", [](lv_event_t*) { showScreen(scr_home); },
          120, 50, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void timingRefreshFields() {
  if (timingSel < 0 || timingSel >= ASSAY_COUNT) return;
  char buf[96];
  snprintf(buf, sizeof(buf), "%s: %ds / %ds", ASSAYS[timingSel].name,
           kinT1[timingSel], kinT2[timingSel]);
  if (lbl_timing_info) lv_label_set_text(lbl_timing_info, buf);
  if (ta_t1) lv_textarea_set_text(ta_t1, String(kinT1[timingSel]).c_str());
  if (ta_t2) lv_textarea_set_text(ta_t2, String(kinT2[timingSel]).c_str());
}

void buildTimingScreen() {
  scr_timing = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_timing);
  lv_label_set_text(title, "Kinetic Timing");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  lbl_timing_info = lv_label_create(scr_timing);
  lv_obj_align(lbl_timing_info, LV_ALIGN_TOP_MID, 0, 44);

  // One button per kinetic assay; assay index carried in user_data.
  int row = 0;
  timingSel = 0;
  for (int i = 0; i < ASSAY_COUNT; i++) {
    if (strcmp(ASSAYS[i].type, "kinetic") != 0) continue;
    if (strcmp(ASSAYS[i].key, "creatinine") == 0 || row == 0) timingSel = i;
    int bx = (row % 2 == 0) ? -115 : 115;
    int by = -130 + (row / 2) * 56;
    lv_obj_t* b = makeBtn(scr_timing, ASSAYS[i].name, [](lv_event_t* e) {
      timingSel = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
      timingRefreshFields();
    }, 170, 46, LV_ALIGN_CENTER, bx, by);
    lv_obj_set_user_data(b, (void*)(intptr_t)i);
    row++;
  }

  lv_obj_t* l1 = lv_label_create(scr_timing);
  lv_label_set_text(l1, "Read 1 (sec)");
  lv_obj_align(l1, LV_ALIGN_CENTER, -115, 92);
  lv_obj_t* l2 = lv_label_create(scr_timing);
  lv_label_set_text(l2, "Read 2 (sec)");
  lv_obj_align(l2, LV_ALIGN_CENTER, 115, 92);
  ta_t1 = lv_textarea_create(scr_timing);
  lv_obj_set_size(ta_t1, 170, 50);
  lv_obj_align(ta_t1, LV_ALIGN_CENTER, -115, 128);
  lv_textarea_set_one_line(ta_t1, true);
  lv_textarea_set_max_length(ta_t1, 3);
  ta_t2 = lv_textarea_create(scr_timing);
  lv_obj_set_size(ta_t2, 170, 50);
  lv_obj_align(ta_t2, LV_ALIGN_CENTER, 115, 128);
  lv_textarea_set_one_line(ta_t2, true);
  lv_textarea_set_max_length(ta_t2, 3);

  makeBtn(scr_timing, "Save", [](lv_event_t*) {
    String s1 = lv_textarea_get_text(ta_t1);
    String s2 = lv_textarea_get_text(ta_t2);
    auto digits = [](const String& s) {
      if (s.length() == 0) return false;
      for (unsigned int i = 0; i < s.length(); i++)
        if (!isdigit((unsigned char)s[i])) return false;
      return true;
    };
    if (!digits(s1) || !digits(s2)) {
      lv_label_set_text(lbl_timing_info, "Times must be whole seconds");
      return;
    }
    int t1 = s1.toInt(), t2 = s2.toInt();
    if (t1 < 0 || t2 <= t1 || t2 > 600) {
      lv_label_set_text(lbl_timing_info, "Need 0 <= t1 < t2 <= 600");
      return;
    }
    kinT1[timingSel] = t1;
    kinT2[timingSel] = t2;
    timingSaveOne(timingSel);
    timingRefreshFields();
    lv_label_set_text(lbl_timing_info, "Saved");
  }, 170, 56, LV_ALIGN_CENTER, 0, 190);
  makeBtn(scr_timing, "Back", [](lv_event_t*) { showScreen(scr_cal); },
          100, 50, LV_ALIGN_BOTTOM_LEFT, 10, -10);

  // Keyboard (none exists elsewhere in v7): tap a field to attach + show.
  kb_timing = lv_keyboard_create(scr_timing);
  lv_obj_set_size(kb_timing, 470, 200);
  lv_obj_align(kb_timing, LV_ALIGN_BOTTOM_MID, 0, -4);
  lv_obj_add_flag(kb_timing, LV_OBJ_FLAG_HIDDEN);
  auto kbShow = [](lv_event_t* e) {
    lv_obj_t* ta = (lv_obj_t*)lv_event_get_user_data(e);
    if (kb_timing && ta) {
      lv_keyboard_set_textarea(kb_timing, ta);
      lv_obj_remove_flag(kb_timing, LV_OBJ_FLAG_HIDDEN);
    }
  };
  lv_obj_add_event_cb(ta_t1, kbShow, LV_EVENT_CLICKED, ta_t1);
  lv_obj_add_event_cb(ta_t2, kbShow, LV_EVENT_CLICKED, ta_t2);
  lv_obj_add_event_cb(kb_timing, [](lv_event_t*) {
    lv_obj_add_flag(kb_timing, LV_OBJ_FLAG_HIDDEN);
  }, LV_EVENT_READY, nullptr);

  timingRefreshFields();
}

void buildQCScreen() {
  scr_qc = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_qc);
  lv_label_set_text(title, "Quality Control");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  lbl_qc_info = lv_label_create(scr_qc);
  lv_obj_align(lbl_qc_info, LV_ALIGN_TOP_MID, 0, 40);

  ta_qc_target = lv_textarea_create(scr_qc);
  lv_obj_set_size(ta_qc_target, 180, 50);
  lv_obj_align(ta_qc_target, LV_ALIGN_CENTER, -110, -140);
  lv_textarea_set_one_line(ta_qc_target, true);
  lv_textarea_set_placeholder_text(ta_qc_target, "Target");
  ta_qc_sd = lv_textarea_create(scr_qc);
  lv_obj_set_size(ta_qc_sd, 180, 50);
  lv_obj_align(ta_qc_sd, LV_ALIGN_CENTER, 110, -140);
  lv_textarea_set_one_line(ta_qc_sd, true);
  lv_textarea_set_placeholder_text(ta_qc_sd, "SD");

  makeBtn(scr_qc, "Set L1", [](lv_event_t*) {
    qcTarget[currentAssay][0].target = String(lv_textarea_get_text(ta_qc_target)).toFloat();
    qcTarget[currentAssay][0].sd = String(lv_textarea_get_text(ta_qc_sd)).toFloat();
    qcTarget[currentAssay][0].set = true;
    saveQC(); refreshQCScreen();
  }, 110, 50, LV_ALIGN_CENTER, -150, -80);
  makeBtn(scr_qc, "Set L2", [](lv_event_t*) {
    qcTarget[currentAssay][1].target = String(lv_textarea_get_text(ta_qc_target)).toFloat();
    qcTarget[currentAssay][1].sd = String(lv_textarea_get_text(ta_qc_sd)).toFloat();
    qcTarget[currentAssay][1].set = true;
    saveQC(); refreshQCScreen();
  }, 110, 50, LV_ALIGN_CENTER, -30, -80);
  makeBtn(scr_qc, "Set L3", [](lv_event_t*) {
    qcTarget[currentAssay][2].target = String(lv_textarea_get_text(ta_qc_target)).toFloat();
    qcTarget[currentAssay][2].sd = String(lv_textarea_get_text(ta_qc_sd)).toFloat();
    qcTarget[currentAssay][2].set = true;
    saveQC(); refreshQCScreen();
  }, 110, 50, LV_ALIGN_CENTER, 90, -80);

  makeBtn(scr_qc, "Run L1", [](lv_event_t*) { runQCCheck(0); },
          110, 50, LV_ALIGN_CENTER, -150, -20);
  makeBtn(scr_qc, "Run L2", [](lv_event_t*) { runQCCheck(1); },
          110, 50, LV_ALIGN_CENTER, -30, -20);
  makeBtn(scr_qc, "Run L3", [](lv_event_t*) { runQCCheck(2); },
          110, 50, LV_ALIGN_CENTER, 90, -20);

  qc_list = makeList(scr_qc, 460, 200, 0, 80);
  makeBtn(scr_qc, "Back", [](lv_event_t*) { showScreen(scr_home); },
          120, 50, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildLogScreen() {
  scr_log = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_log);
  lv_label_set_text(title, "Recent Log");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  log_list = makeList(scr_log, 460, 380, 0, 20);
  makeBtn(scr_log, "Back", [](lv_event_t*) { showScreen(scr_home); },
          120, 50, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildResultScreen() {
  scr_result = lv_obj_create(NULL);

  lbl_result_assay = lv_label_create(scr_result);
  lv_obj_align(lbl_result_assay, LV_ALIGN_TOP_MID, 0, 10);

  lbl_countdown = lv_label_create(scr_result);
  lv_obj_align(lbl_countdown, LV_ALIGN_TOP_MID, 0, 36);
  lv_label_set_text(lbl_countdown, "");

  chart_result = lv_chart_create(scr_result);
  lv_obj_set_size(chart_result, 420, 160);
  lv_obj_align(chart_result, LV_ALIGN_TOP_MID, 0, 60);
  lv_chart_set_type(chart_result, LV_CHART_TYPE_LINE);
  lv_chart_set_axis_range(chart_result, LV_CHART_AXIS_PRIMARY_Y, -100, 300);
  lv_chart_set_point_count(chart_result, 32);
  lv_chart_set_div_line_count(chart_result, 4, 6);
  chart_ser = lv_chart_add_series(chart_result, lv_palette_main(LV_PALETTE_CYAN),
                                  LV_CHART_AXIS_PRIMARY_Y);
  lv_chart_set_all_value(chart_result, chart_ser, LV_CHART_POINT_NONE);

  lbl_result_value = lv_label_create(scr_result);
  lv_obj_set_style_text_font(lbl_result_value, &lv_font_montserrat_28, 0);
  lv_obj_align(lbl_result_value, LV_ALIGN_CENTER, 0, 50);

  lbl_result_unit = lv_label_create(scr_result);
  lv_obj_align(lbl_result_unit, LV_ALIGN_CENTER, 0, 95);

  lbl_result_status = lv_label_create(scr_result);
  lv_obj_align(lbl_result_status, LV_ALIGN_CENTER, 0, 125);

  makeBtn(scr_result, "Done", [](lv_event_t*) {
    if (kineticTimer) { lv_timer_del(kineticTimer); kineticTimer = nullptr; }
    kState = K_IDLE;
    refreshHome();
    showScreen(scr_home);
  }, 200, 60, LV_ALIGN_BOTTOM_MID, 0, -20);
}

void buildReportScreen() {
  scr_report = lv_obj_create(NULL);
  lv_obj_t* title = lv_label_create(scr_report);
  lv_label_set_text(title, "Report");
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
  report_list = makeList(scr_report, 460, 380, 0, 20);
  makeBtn(scr_report, "Back", [](lv_event_t*) { refreshHome(); showScreen(scr_home); },
          120, 50, LV_ALIGN_BOTTOM_MID, 0, -10);
}

// ============================================================
// 12. HTTP + BLE
// ============================================================
void handleStatus() {
  StaticJsonDocument<256> doc;
  doc["device"] = BLE_NAME;
  doc["status"] = "ready";
  doc["firmware"] = "7.0.0-standalone-4848s040-lvgl9.6";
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
  float absVal = sanitize(readAbsorbanceAt(wl));
  StaticJsonDocument<128> doc;
  doc["absorbance"] = serialized(String(absVal, 6));
  doc["wavelength"] = wl;
  doc["blank_set"] = blankSet;
  String out; serializeJson(doc, out);
  server.send(200, "application/json", out);
}
void handleSetBlank() {
  performBlank();
  server.send(200, "application/json", "{\"success\":true}");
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
  String c = cmdIn; c.trim();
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
    float absVal = sanitize(readAbsorbanceAt(wl));
    return String("{\"absorbance\":") + String(absVal, 6) +
           ",\"wavelength\":" + String(wl) + "}";
  }
  if (c.startsWith("GET /setBlank")) {
    performBlank();
    return "{\"success\":true,\"blank\":true}";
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
// 13. SETUP + LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Chemistry Analyzer v7.0 Standalone (LVGL v9.6) ===");
  sdReady = initSD();
  loadCalibration();
  loadQC();
  timingLoad();
  initSensor();
  initDisplay();
  buildHomeScreen();
  buildAssayScreen();
  buildPatientScreen();
  buildPanelScreen();
  buildCalScreen();
  buildTimingScreen();
  buildQCScreen();
  buildLogScreen();
  buildResultScreen();
  buildReportScreen();
  refreshHome();
  showScreen(scr_home);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.printf("[WiFi] AP: %s IP: %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  server.on("/status",      HTTP_GET, handleStatus);
  server.on("/calculate",   HTTP_GET, handleCalculate);
  server.on("/setBlank",    HTTP_GET, handleSetBlank);
  server.on("/assays",      HTTP_GET, handleAssays);
  server.begin();
  initBLE();
  Serial.println("[SYSTEM] Ready");
}

void loop() {
  server.handleClient();
  lv_timer_handler();
  delay(2);
}TP_GET, handleStatus);
  server.on("/calculate",   HTTP_GET, handleCalculate);
  server.on("/setBlank",    HTTP_GET, handleSetBlank);
  server.on("/assays",      HTTP_GET, handleAssays);
  server.begin();
  initBLE();
  Serial.println("[SYSTEM] Ready");
}

void loop() {
  server.handleClient();
  lv_timer_handler();
  delay(2);
}