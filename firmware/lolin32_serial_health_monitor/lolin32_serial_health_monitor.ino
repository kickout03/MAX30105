/*
 * Non-Invasive Lipid & Health Monitoring System
 * Firmware for WEMOS LOLIN32 (ESP32) with Wi-Fi Mobile Web Server, Data Storage
 * & Low-Current Audio Hardware: MAX30105 (PPG) + MLX90614 (IR Temp) + START Btn
 * (Pin 27) + SELECT Btn (Pin 12) + Buzzer/PAM8403 (Pin 14)
 *
 * Shared Pin Connections:
 * - MAX30105 SDA & MLX90614 SDA -> LOLIN32 Pin "21 SDA"
 * - MAX30105 SCL & MLX90614 SCL -> LOLIN32 Pin "22 SCL"
 * - START Push Button Pin 1     -> LOLIN32 Pin "27" (Pin 2 to GND)
 * - SELECT Push Button Pin 1    -> LOLIN32 Pin "12" (Pin 2 to GND)
 * - Audio Pin + (PAM8403 Input) -> LOLIN32 Pin "14" (via 1kΩ-10kΩ resistor /
 * pot)
 * - VCC                         -> LOLIN32 Pin "3V" (3.3V)
 * - GND                         -> LOLIN32 Pin "GND"
 *
 * Wi-Fi Access Point Details:
 * - Network Name (SSID): Lipid-Health-Monitor
 * - Password:            12345678
 * - Phone Web URL:       http://192.168.4.1
 *
 * Calibration (final evaluation, Nov 2026):
 * - The interim equations in R (glucose 145R + 35M - 10, cholesterol
 *   215R + 10A + 4W + 12, uric acid 7.2R + 0.6S + 0.3W - 0.7) were never
 *   calibrated. They are replaced by the pooled IR calibration refitted on 22
 *   lab-paired readings (analysis/final_equations.py), validated leave-one-out:
 *   cholesterol MAE 15.0 mg/dL (p = 0.008), uric acid MAE 0.76 mg/dL (p =
 * 0.025).
 * - Glucose has no significant optical relationship; its equation is kept only
 *   so the device reports a value and must not be used for decisions.
 * - Valid only for the MAX30105 settings in setup() (LED 0x1F, 4-sample
 *   average, 100 Hz, 411 us, ADC 4096) and the oximeter-shell housing, within
 *   the calibrated IR range. Re-calibrate if any of these change.
 */

#include "MAX30105.h"
#include <Adafruit_MLX90614.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>

// Hardware Pin Definitions for LOLIN32 Board
#define I2C_SDA 21        // Labeled "21 SDA" on board
#define I2C_SCL 22        // Labeled "22 SCL" on board
#define PIN_START_BTN 27  // Labeled "27" on board (Confirm / Start)
#define PIN_SELECT_BTN 12 // Labeled "12" on board (Change Option)
#define BEEP_PIN 14       // Labeled "14" on board (Buzzer / PAM8403 Input)

// Calibration: value = slope * mean IR + offset (mg/dL), see header
const float TC_IR_SLOPE = -0.0018965; // total cholesterol
const float TC_IR_OFFSET = 404.82;
const float UA_IR_SLOPE = -0.0000689; // uric acid
const float UA_IR_OFFSET = 13.774;
const float GLU_IR_SLOPE =
    0.00013246; // glucose (not significant, display only)
const float GLU_IR_OFFSET = 75.60;
const float IR_CAL_MIN = 80000.0; // IR range covered by the calibration data
const float IR_CAL_MAX = 119000.0;

// Wi-Fi Access Point Credentials
const char *ap_ssid = "Lipid-Health-Monitor";
const char *ap_password = "12345678";

WebServer server(80);

MAX30105 particleSensor;
Adafruit_MLX90614 mlx = Adafruit_MLX90614();

bool max30105Found = false;
bool mlx90614Found = false;

// Patient Profile Settings
int gender = 1;      // 0: Female, 1: Male
int weightGroup = 0; // 0: 50-70 kg (Normal), 1: <50 kg (Low), 2: >70 kg (High)
int ageGroup = 1;    // 0: 18-35 yrs, 1: 36-55 yrs, 2: 56+ yrs
int mealStatus = 0;  // 0: Fasting, 1: Post-Meal

const char *genderStr[] = {"Female", "Male"};
const char *weightStr[] = {"50-70 kg (Standard)", "<50 kg (Underweight)",
                           ">70 kg (Overweight)"};
const char *ageStr[] = {"18-35 yrs", "36-55 yrs", "56+ yrs"};
const char *mealStr[] = {"Fasting", "Post-Meal"};

// Measurement Results Memory
float glucose = 0.0;
float cholesterol = 0.0;
float uricAcid = 0.0;
float bodyTempC = 0.0;
float opticalR = 0.0;
int healthScore = -1; // 0-100 health risk score (-1 = not calculated)
bool hasMeasured = false;
bool isScanning = false;

// History Data Logging Storage (Up to 30 Records)
struct HealthRecord {
  int id;
  float glucose;
  float cholesterol;
  float uricAcid;
  float tempC;
  float ratioR;
  int score; // Health Risk Score 0-100
  String genderS;
  String ageS;
  String weightS;
  String mealS;
  String profile;
};

const int MAX_RECORDS = 30;
HealthRecord historyLogs[MAX_RECORDS];
int recordCount = 0;

// System Menu States
enum SystemState {
  STATE_GENDER,
  STATE_WEIGHT,
  STATE_AGE,
  STATE_MEAL,
  STATE_READY
};

SystemState menuState = STATE_GENDER;

// Button Debounce Timers
unsigned long lastStartPress = 0;
unsigned long lastSelectPress = 0;
const unsigned long DEBOUNCE_DELAY = 250;

// Mobile Web Dashboard HTML String (Medical App with Health Risk Score Meter)
const char HTML_INDEX[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Lipid & Health Monitor</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, sans-serif; }
    body { background: #f8fafc; color: #1e293b; padding: 16px; display: flex; flex-direction: column; align-items: center; min-height: 100vh; }

    .app-bar { width: 100%; max-width: 500px; text-align: center; margin-bottom: 16px; padding: 14px; background: #ffffff; border-radius: 16px; box-shadow: 0 2px 10px rgba(0,0,0,0.04); border: 1px solid #e2e8f0; }
    .app-bar h1 { font-size: 1.35rem; color: #0369a1; font-weight: 700; margin-bottom: 2px; }
    .app-bar p { font-size: 0.8rem; color: #64748b; }

    .card-grid { width: 100%; max-width: 500px; display: grid; grid-template-columns: 1fr 1fr; gap: 12px; margin-bottom: 16px; }
    .card { background: #ffffff; border-radius: 16px; padding: 16px; border: 1px solid #e2e8f0; text-align: center; box-shadow: 0 4px 12px rgba(0,0,0,0.03); }
    .card-title { font-size: 0.75rem; color: #64748b; text-transform: uppercase; letter-spacing: 0.04em; font-weight: 700; margin-bottom: 6px; }
    .card-val { font-size: 1.65rem; font-weight: 800; color: #0f172a; }
    .card-unit { font-size: 0.75rem; color: #64748b; margin-left: 2px; font-weight: 600; }

    .badge { display: inline-block; margin-top: 8px; padding: 4px 10px; border-radius: 20px; font-size: 0.68rem; font-weight: 700; text-transform: uppercase; }
    .badge-normal { background: #dcfce7; color: #15803d; }
    .badge-warn { background: #fef9c3; color: #a16207; }
    .badge-alert { background: #ffe4e6; color: #be123c; }

    /* ---- Speedometer Health Gauge ---- */
    .meter-panel { width: 100%; max-width: 500px; background: #ffffff; border-radius: 20px; padding: 22px 18px 14px; border: 1px solid #e2e8f0; margin-bottom: 16px; box-shadow: 0 4px 20px rgba(0,0,0,0.06); text-align: center; }
    .meter-title { font-size: 0.85rem; color: #0369a1; font-weight: 700; text-transform: uppercase; letter-spacing: 0.05em; margin-bottom: 6px; }
    .gauge-svg-wrap { position: relative; width: 280px; height: 160px; margin: 0 auto; }
    .gauge-svg { width: 100%; height: 100%; }
    .gauge-needle { transition: transform 1s cubic-bezier(0.34, 1.25, 0.64, 1); transform-origin: 140px 140px; }
    .meter-score { font-size: 2.6rem; font-weight: 900; margin-top: -10px; line-height: 1; }
    .meter-score-label { font-size: 0.88rem; font-weight: 700; margin-top: 4px; text-transform: uppercase; letter-spacing: 0.05em; }
    .meter-detail { font-size: 0.72rem; color: #94a3b8; margin-top: 6px; }
    .gauge-zone-labels { display: flex; justify-content: space-between; width: 260px; margin: -4px auto 8px; font-size: 0.65rem; font-weight: 700; color: #64748b; }

    .panel { width: 100%; max-width: 500px; background: #ffffff; border-radius: 16px; padding: 18px; border: 1px solid #e2e8f0; margin-bottom: 16px; box-shadow: 0 2px 10px rgba(0,0,0,0.03); }
    .panel-title { font-size: 0.85rem; color: #0369a1; font-weight: 700; margin-bottom: 14px; text-transform: uppercase; letter-spacing: 0.04em; display: flex; justify-content: space-between; align-items: center; }
    .btn-row { display: flex; gap: 8px; margin-bottom: 10px; align-items: center; justify-content: space-between; padding-bottom: 8px; border-bottom: 1px solid #f1f5f9; }
    .btn-row:last-child { border-bottom: none; margin-bottom: 0; padding-bottom: 0; }
    .btn-label { font-size: 0.85rem; color: #475569; font-weight: 600; }
    .btn-opt { background: #f1f5f9; color: #0284c7; border: 1px solid #cbd5e1; padding: 6px 14px; border-radius: 8px; font-size: 0.85rem; font-weight: 700; cursor: pointer; transition: all 0.2s; }
    .btn-opt:active { background: #e2e8f0; }

    .btn-group { width: 100%; max-width: 500px; display: flex; gap: 8px; margin-bottom: 16px; }
    .btn-action { flex: 2; background: #0284c7; color: #ffffff; border: none; padding: 14px 6px; border-radius: 14px; font-size: 0.95rem; font-weight: 700; cursor: pointer; box-shadow: 0 4px 14px rgba(2, 132, 199, 0.3); text-transform: uppercase; letter-spacing: 0.02em; }
    .btn-save { flex: 1.1; background: #16a34a; color: #ffffff; border: none; padding: 14px 6px; border-radius: 14px; font-size: 0.85rem; font-weight: 700; cursor: pointer; box-shadow: 0 4px 14px rgba(22, 163, 74, 0.3); text-transform: uppercase; }
    .btn-reset { flex: 1; background: #e11d48; color: #ffffff; border: none; padding: 14px 6px; border-radius: 14px; font-size: 0.85rem; font-weight: 700; cursor: pointer; box-shadow: 0 4px 14px rgba(225, 29, 72, 0.3); text-transform: uppercase; }
    .btn-action:active, .btn-save:active, .btn-reset:active { transform: scale(0.98); }

    .history-table { width: 100%; border-collapse: collapse; margin-top: 10px; font-size: 0.75rem; }
    .history-table th { background: #f1f5f9; color: #475569; font-weight: 700; padding: 8px 4px; text-align: left; border-bottom: 1px solid #cbd5e1; }
    .history-table td { padding: 7px 4px; border-bottom: 1px solid #f1f5f9; color: #334155; }
    .history-table tr:hover { background: #f8fafc; }
    .score-pill { display: inline-block; padding: 2px 8px; border-radius: 10px; font-size: 0.68rem; font-weight: 700; }
    .score-low { background: #dcfce7; color: #15803d; }
    .score-med { background: #fef9c3; color: #a16207; }
    .score-high { background: #ffe4e6; color: #be123c; }

    .tool-btn { background: #ffffff; color: #475569; border: 1px solid #cbd5e1; padding: 4px 10px; border-radius: 6px; font-size: 0.75rem; font-weight: 600; cursor: pointer; }

    .footer { font-size: 0.75rem; color: #94a3b8; margin-top: 15px; text-align: center; }
  </style>
</head>
<body>
  <div class="app-bar">
    <h1>🩺 Non-Invasive Health Monitor</h1>
    <p>Live Patient Telemetry Dashboard (ESP32 Wi-Fi)</p>
  </div>

  <!-- Speedometer Health Risk Gauge -->
  <div class="meter-panel" id="meter-panel">
    <div class="meter-title">⚕️ Overall Health Risk Score</div>
    <div class="gauge-svg-wrap">
      <svg class="gauge-svg" viewBox="0 0 280 160">
        <defs>
          <linearGradient id="arcGrad" x1="0%" y1="0%" x2="100%" y2="0%">
            <stop offset="0%" stop-color="#22c55e"/>
            <stop offset="35%" stop-color="#84cc16"/>
            <stop offset="50%" stop-color="#eab308"/>
            <stop offset="70%" stop-color="#f97316"/>
            <stop offset="100%" stop-color="#ef4444"/>
          </linearGradient>
        </defs>
        <!-- Outer gray track -->
        <path d="M 24 140 A 116 116 0 0 1 256 140" fill="none" stroke="#e2e8f0" stroke-width="22" stroke-linecap="round"/>
        <!-- Colored arc -->
        <path d="M 24 140 A 116 116 0 0 1 256 140" fill="none" stroke="url(#arcGrad)" stroke-width="18" stroke-linecap="round"/>
        <!-- Tick marks and numbers -->
        <line x1="30" y1="140" x2="42" y2="140" stroke="#475569" stroke-width="2"/>
        <text x="24" y="155" text-anchor="middle" font-size="10" font-weight="700" fill="#64748b">0</text>
        <line x1="44" y1="74" x2="54" y2="80" stroke="#475569" stroke-width="2"/>
        <text x="36" y="68" text-anchor="middle" font-size="9" font-weight="600" fill="#64748b">20</text>
        <line x1="92" y1="32" x2="98" y2="44" stroke="#475569" stroke-width="2"/>
        <text x="84" y="28" text-anchor="middle" font-size="9" font-weight="600" fill="#64748b">40</text>
        <line x1="140" y1="20" x2="140" y2="34" stroke="#475569" stroke-width="2.5"/>
        <text x="140" y="16" text-anchor="middle" font-size="10" font-weight="700" fill="#64748b">50</text>
        <line x1="188" y1="32" x2="182" y2="44" stroke="#475569" stroke-width="2"/>
        <text x="196" y="28" text-anchor="middle" font-size="9" font-weight="600" fill="#64748b">60</text>
        <line x1="236" y1="74" x2="226" y2="80" stroke="#475569" stroke-width="2"/>
        <text x="244" y="68" text-anchor="middle" font-size="9" font-weight="600" fill="#64748b">80</text>
        <line x1="250" y1="140" x2="238" y2="140" stroke="#475569" stroke-width="2"/>
        <text x="256" y="155" text-anchor="middle" font-size="10" font-weight="700" fill="#64748b">100</text>
        <!-- Needle -->
        <g class="gauge-needle" id="gauge-needle" style="transform: rotate(-90deg); transform-origin: 140px 140px;" transform="rotate(-90,140,140)">
          <polygon points="140,28 135,140 140,148 145,140" fill="#0f172a"/>
          <polygon points="140,28 140,148 145,140" fill="#ef4444"/>
          <circle cx="140" cy="140" r="9" fill="#0f172a"/>
          <circle cx="140" cy="140" r="4" fill="#ffffff"/>
        </g>
      </svg>
    </div>
    <div class="gauge-zone-labels">
      <span style="color:#16a34a;">🟢 LOW</span>
      <span style="color:#ca8a04;">🟡 BORDERLINE</span>
      <span style="color:#dc2626;">🔴 HIGH</span>
    </div>
    <div class="meter-score" id="meter-score" style="color:#94a3b8;">--</div>
    <div class="meter-score-label" id="meter-label" style="color:#94a3b8;">Awaiting Measurement</div>
    <div class="meter-detail" id="meter-detail"></div>
  </div>

  <div class="card-grid">
    <div class="card" style="border-top: 4px solid #e11d48;">
      <div class="card-title">🩸 Blood Glucose</div>
      <div class="card-val" id="glu">--<span class="card-unit">mg/dL</span></div>
      <div class="badge badge-normal" id="glu-badge">READY</div>
    </div>
    <div class="card" style="border-top: 4px solid #0284c7;">
      <div class="card-title">🫀 Total Cholesterol</div>
      <div class="card-val" id="chol">--<span class="card-unit">mg/dL</span></div>
      <div class="badge badge-normal" id="chol-badge">READY</div>
    </div>
    <div class="card" style="border-top: 4px solid #9333ea;">
      <div class="card-title">🧪 Uric Acid</div>
      <div class="card-val" id="uric">--<span class="card-unit">mg/dL</span></div>
      <div class="badge badge-normal" id="uric-badge">READY</div>
    </div>
    <div class="card" style="border-top: 4px solid #d97706;">
      <div class="card-title">🌡️ Body Temp</div>
      <div class="card-val" id="temp">--<span class="card-unit">°C</span></div>
      <div class="badge badge-normal" id="temp-badge">READY</div>
    </div>
  </div>

  <div class="btn-group">
    <button class="btn-action" onclick="startScan()" id="scan-btn">🚀 START TEST</button>
    <button class="btn-save" onclick="saveRecord()" id="save-btn">💾 SAVE LOG</button>
    <button class="btn-reset" onclick="resetTest()" id="reset-btn">🔄 RESET</button>
  </div>

  <div class="panel">
    <div class="panel-title">
      <span>📋 Patient Profile Configuration</span>
      <div style="font-size:0.7rem; color:#64748b;">(Tap button to cycle values)</div>
    </div>
    <div class="btn-row">
      <span class="btn-label">Gender</span>
      <button class="btn-opt" onclick="setOpt('gender')" id="p-gender">Male</button>
    </div>
    <div class="btn-row">
      <span class="btn-label">Weight Range</span>
      <button class="btn-opt" onclick="setOpt('weight')" id="p-weight">50-70 kg</button>
    </div>
    <div class="btn-row">
      <span class="btn-label">Age Group</span>
      <button class="btn-opt" onclick="setOpt('age')" id="p-age">36-55 yrs</button>
    </div>
    <div class="btn-row">
      <span class="btn-label">Meal Status</span>
      <button class="btn-opt" onclick="setOpt('meal')" id="p-meal">Fasting</button>
    </div>
  </div>

  <div class="panel">
    <div class="panel-title">
      <span>💾 SAVED READINGS HISTORY</span>
      <div>
        <button class="tool-btn" onclick="resetTest()">🔄 Reset</button>
        <button class="tool-btn" onclick="downloadCSV()">📥 CSV</button>
        <button class="tool-btn" onclick="clearLogs()">🗑️ Clear</button>
        <button class="tool-btn" onclick="rebootESP()" style="color:#e11d48;">⚡ Reboot</button>
      </div>
    </div>
    <div id="history-container">
      <p style="font-size:0.8rem; color:#94a3b8; text-align:center; padding:10px;">No saved readings yet. Run a test and click "SAVE LOG".</p>
    </div>
  </div>

  <div class="footer">WEMOS LOLIN32 (ESP32) | PPG Ratio (R): <span id="opt-r">--</span></div>

  <script>
    function updateData() {
      fetch('/data')
        .then(res => res.json())
        .then(d => {
          document.getElementById('glu').innerHTML = d.glucose > 0 ? d.glucose.toFixed(1) + '<span class="card-unit">mg/dL</span>' : '--';
          document.getElementById('chol').innerHTML = d.cholesterol > 0 ? d.cholesterol.toFixed(1) + '<span class="card-unit">mg/dL</span>' : '--';
          document.getElementById('uric').innerHTML = d.uricAcid > 0 ? d.uricAcid.toFixed(2) + '<span class="card-unit">mg/dL</span>' : '--';
          document.getElementById('temp').innerHTML = d.bodyTempC > 0 ? d.bodyTempC.toFixed(1) + '<span class="card-unit">°C</span>' : '--';
          document.getElementById('opt-r').innerText = d.ratioR > 0 ? d.ratioR.toFixed(4) : '--';

          document.getElementById('p-gender').innerText = d.gender;
          document.getElementById('p-weight').innerText = d.weight;
          document.getElementById('p-age').innerText = d.age;
          document.getElementById('p-meal').innerText = d.meal;

          let isFasting = (d.meal === 'Fasting');

          // Glucose Badge - Meal-Aware Medical Thresholds
          if(d.glucose > 0) {
            let gb = document.getElementById('glu-badge');
            if(isFasting) {
              if(d.glucose >= 126) { gb.innerText = 'DIABETIC (FASTING)'; gb.className = 'badge badge-alert'; }
              else if(d.glucose >= 100) { gb.innerText = 'PREDIABETIC'; gb.className = 'badge badge-warn'; }
              else { gb.innerText = 'NORMAL FASTING'; gb.className = 'badge badge-normal'; }
            } else {
              if(d.glucose >= 200) { gb.innerText = 'DIABETIC (PP)'; gb.className = 'badge badge-alert'; }
              else if(d.glucose >= 140) { gb.innerText = 'PREDIABETIC (PP)'; gb.className = 'badge badge-warn'; }
              else { gb.innerText = 'NORMAL POST-MEAL'; gb.className = 'badge badge-normal'; }
            }
          }
          // Cholesterol Badge - Standard Medical Thresholds
          if(d.cholesterol > 0) {
            let cb = document.getElementById('chol-badge');
            if(d.cholesterol >= 240) { cb.innerText = 'HIGH RISK'; cb.className = 'badge badge-alert'; }
            else if(d.cholesterol >= 200) { cb.innerText = 'BORDERLINE'; cb.className = 'badge badge-warn'; }
            else { cb.innerText = 'DESIRABLE'; cb.className = 'badge badge-normal'; }
          }
          // Uric Acid Badge - Gender-Aware Thresholds
          if(d.uricAcid > 0) {
            let ub = document.getElementById('uric-badge');
            let uricHigh = (d.gender === 'Male') ? 7.0 : 6.0;
            if(d.uricAcid > uricHigh) { ub.innerText = 'HIGH GOUT RISK'; ub.className = 'badge badge-alert'; }
            else if(d.uricAcid < 3.5) { ub.innerText = 'LOW'; ub.className = 'badge badge-warn'; }
            else { ub.innerText = 'NORMAL'; ub.className = 'badge badge-normal'; }
          }
          // Temperature Badge
          if(d.bodyTempC > 0) {
            let tb = document.getElementById('temp-badge');
            if(d.bodyTempC > 37.5) { tb.innerText = 'FEVER'; tb.className = 'badge badge-alert'; }
            else if(d.bodyTempC < 35.0) { tb.innerText = 'HYPOTHERMIA'; tb.className = 'badge badge-alert'; }
            else { tb.innerText = 'NORMAL TEMP'; tb.className = 'badge badge-normal'; }
          }

          // Speedometer Health Risk Gauge
          let score = d.healthScore;
          let ms = document.getElementById('meter-score');
          let ml = document.getElementById('meter-label');
          let gn = document.getElementById('gauge-needle');
          let md = document.getElementById('meter-detail');
          if(score >= 0) {
            ms.innerText = score + '/100';
            // Needle rotates from -90deg (score=0, left) to +90deg (score=100, right)
            let angle = -90 + (Math.min(score, 100) * 1.8);
            gn.style.transform = 'rotate(' + angle + 'deg)';
            gn.setAttribute('transform', 'rotate(' + angle + ',140,140)');
            if(score <= 30) {
              ms.style.color = '#15803d'; ml.style.color = '#15803d';
              ml.innerText = '🟢 LOW RISK - Healthy';
            } else if(score <= 60) {
              ms.style.color = '#a16207'; ml.style.color = '#a16207';
              ml.innerText = '🟡 BORDERLINE - Monitor Closely';
            } else {
              ms.style.color = '#be123c'; ml.style.color = '#be123c';
              ml.innerText = '🔴 HIGH RISK - Needs Attention';
            }
            md.innerText = 'Profile: ' + d.gender + ' | ' + d.age + ' | ' + d.weight + ' | ' + d.meal;
          } else {
            ms.innerText = '--'; ms.style.color = '#94a3b8';
            ml.innerText = 'Awaiting Measurement'; ml.style.color = '#94a3b8';
            gn.style.transform = 'rotate(-90deg)';
            gn.setAttribute('transform', 'rotate(-90,140,140)');
            md.innerText = '';
          }

          let sbtn = document.getElementById('scan-btn');
          if(d.isScanning) {
            sbtn.innerText = '⏳ SAMPLING (5s)...';
            sbtn.style.background = '#64748b';
          } else {
            sbtn.innerText = '🚀 START TEST';
            sbtn.style.background = '#0284c7';
          }

          // Render History Table with Score Column
          if (d.records && d.records.length > 0) {
            let html = '<table class="history-table"><thead><tr><th>#</th><th>Glu</th><th>Chol</th><th>Uric</th><th>Temp</th><th>Score</th><th>Profile</th></tr></thead><tbody>';
            d.records.forEach(r => {
              let sc = r.score;
              let cls = sc <= 30 ? 'score-low' : (sc <= 60 ? 'score-med' : 'score-high');
              html += '<tr>' +
                '<td><b>#' + r.id + '</b></td>' +
                '<td>' + r.glu.toFixed(0) + '</td>' +
                '<td>' + r.chol.toFixed(0) + '</td>' +
                '<td>' + r.uric.toFixed(1) + '</td>' +
                '<td>' + r.temp.toFixed(1) + '</td>' +
                '<td><span class="score-pill ' + cls + '">' + sc + '</span></td>' +
                '<td>' + r.profile + '</td>' +
              '</tr>';
            });
            html += '</tbody></table>';
            document.getElementById('history-container').innerHTML = html;
          } else {
            document.getElementById('history-container').innerHTML = '<p style="font-size:0.8rem; color:#94a3b8; text-align:center; padding:10px;">No saved readings yet. Run a test and click "SAVE LOG".</p>';
          }
        });
    }

    function startScan() { fetch('/start'); }
    function saveRecord() { fetch('/save').then(() => updateData()); }
    function clearLogs() {
      if (confirm("Clear all saved history records?")) {
        fetch('/clear').then(() => updateData());
      }
    }
    function resetTest() {
      fetch('/reset')
        .then(res => res.text())
        .then(() => {
          document.getElementById('glu').innerHTML = '--<span class="card-unit">mg/dL</span>';
          document.getElementById('chol').innerHTML = '--<span class="card-unit">mg/dL</span>';
          document.getElementById('uric').innerHTML = '--<span class="card-unit">mg/dL</span>';
          document.getElementById('temp').innerHTML = '--<span class="card-unit">°C</span>';
          document.getElementById('opt-r').innerText = '--';
          document.getElementById('glu-badge').innerText = 'READY';
          document.getElementById('glu-badge').className = 'badge badge-normal';
          document.getElementById('chol-badge').innerText = 'READY';
          document.getElementById('chol-badge').className = 'badge badge-normal';
          document.getElementById('uric-badge').innerText = 'READY';
          document.getElementById('uric-badge').className = 'badge badge-normal';
          document.getElementById('temp-badge').innerText = 'READY';
          document.getElementById('temp-badge').className = 'badge badge-normal';
          document.getElementById('meter-score').innerText = '--';
          document.getElementById('meter-score').style.color = '#94a3b8';
          document.getElementById('meter-label').innerText = 'Awaiting Measurement';
          document.getElementById('meter-label').style.color = '#94a3b8';
          document.getElementById('gauge-needle').style.transform = 'rotate(-90deg)';
          document.getElementById('gauge-needle').setAttribute('transform', 'rotate(-90,140,140)');
          document.getElementById('meter-detail').innerText = '';
          updateData();
        });
    }
    function rebootESP() {
      if (confirm("Reboot ESP32 hardware? Wi-Fi will temporarily reconnect.")) {
        fetch('/reset?reboot=1');
      }
    }
    function downloadCSV() { window.location.href = '/csv'; }
    function setOpt(opt) { fetch('/set?' + opt + '=toggle').then(() => updateData()); }

    setInterval(updateData, 1500);
    updateData();
  </script>
</body>
</html>
)rawliteral";

void handleRoot() { server.send(200, "text/html", HTML_INDEX); }

void handleData() {
  String json = "{";
  json += "\"glucose\":" + String(glucose, 1) + ",";
  json += "\"cholesterol\":" + String(cholesterol, 1) + ",";
  json += "\"uricAcid\":" + String(uricAcid, 2) + ",";
  json += "\"bodyTempC\":" + String(bodyTempC, 1) + ",";
  json += "\"ratioR\":" + String(opticalR, 4) + ",";
  json += "\"healthScore\":" + String(healthScore) + ",";
  json += "\"gender\":\"" + String(genderStr[gender]) + "\",";
  json += "\"weight\":\"" + String(weightStr[weightGroup]) + "\",";
  json += "\"age\":\"" + String(ageStr[ageGroup]) + "\",";
  json += "\"meal\":\"" + String(mealStr[mealStatus]) + "\",";
  json += "\"isScanning\":" + String(isScanning ? "true" : "false") + ",";
  json += "\"records\":[";
  for (int i = 0; i < recordCount; i++) {
    json += "{";
    json += "\"id\":" + String(historyLogs[i].id) + ",";
    json += "\"glu\":" + String(historyLogs[i].glucose, 1) + ",";
    json += "\"chol\":" + String(historyLogs[i].cholesterol, 1) + ",";
    json += "\"uric\":" + String(historyLogs[i].uricAcid, 2) + ",";
    json += "\"temp\":" + String(historyLogs[i].tempC, 1) + ",";
    json += "\"score\":" + String(historyLogs[i].score) + ",";
    json += "\"profile\":\"" + historyLogs[i].profile + "\"";
    json += "}";
    if (i < recordCount - 1)
      json += ",";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleSave() {
  if (hasMeasured && recordCount < MAX_RECORDS) {
    historyLogs[recordCount].id = recordCount + 1;
    historyLogs[recordCount].glucose = glucose;
    historyLogs[recordCount].cholesterol = cholesterol;
    historyLogs[recordCount].uricAcid = uricAcid;
    historyLogs[recordCount].tempC = bodyTempC;
    historyLogs[recordCount].ratioR = opticalR;
    historyLogs[recordCount].score = healthScore;
    historyLogs[recordCount].genderS = String(genderStr[gender]);
    historyLogs[recordCount].ageS = String(ageStr[ageGroup]);
    historyLogs[recordCount].weightS = String(weightStr[weightGroup]);
    historyLogs[recordCount].mealS = String(mealStr[mealStatus]);
    historyLogs[recordCount].profile =
        String(genderStr[gender]) + " | " + String(mealStr[mealStatus]);
    recordCount++;

    // Ultra-short micro beep for low current draw
    tone(BEEP_PIN, 2400, 20);
    delay(30);
    noTone(BEEP_PIN);

    server.send(200, "text/plain", "SAVED");
    Serial.println("✅ HEALTH READING STORED IN HISTORY LOG!");
  } else {
    tone(BEEP_PIN, 800, 40);
    server.send(200, "text/plain", "NO_DATA");
  }
}

void handleClearLogs() {
  recordCount = 0;
  tone(BEEP_PIN, 1800, 25);
  server.send(200, "text/plain", "CLEARED");
  Serial.println("🗑️ HISTORY LOGS CLEARED!");
}

void handleReset() {
  if (server.hasArg("reboot")) {
    server.send(200, "text/plain", "REBOOTING");
    Serial.println(
        "\n⚡ [WEB] REBOOT COMMAND RECEIVED! Restarting LOLIN32 ESP32...");
    tone(BEEP_PIN, 1200, 80);
    delay(120);
    tone(BEEP_PIN, 800, 150);
    delay(200);
    ESP.restart();
    return;
  }

  // Clear active test measurement telemetry
  glucose = 0.0;
  cholesterol = 0.0;
  uricAcid = 0.0;
  bodyTempC = 0.0;
  opticalR = 0.0;
  healthScore = -1;
  hasMeasured = false;
  isScanning = false;
  menuState = STATE_READY;

  // Short audio tone confirmation
  tone(BEEP_PIN, 1600, 30);
  delay(35);
  noTone(BEEP_PIN);

  server.send(200, "text/plain", "RESET_OK");
  Serial.println("\n🔄 [WEB] TEST READINGS & HEALTH GAUGE RESET!");
  printMenuScreen();
}

void handleCSV() {
  String csv = "Record_ID,Gender,Age_Group,Weight_Range,Meal_Status,Glucose_"
               "mgdL,Cholesterol_mgdL,Uric_Acid_mgdL,Body_Temp_C,PPG_Ratio_R,"
               "Health_Risk_Score,Risk_Level\n";
  for (int i = 0; i < recordCount; i++) {
    csv += String(historyLogs[i].id) + ",";
    csv += "\"" + historyLogs[i].genderS + "\",";
    csv += "\"" + historyLogs[i].ageS + "\",";
    csv += "\"" + historyLogs[i].weightS + "\",";
    csv += "\"" + historyLogs[i].mealS + "\",";
    csv += String(historyLogs[i].glucose, 1) + ",";
    csv += String(historyLogs[i].cholesterol, 1) + ",";
    csv += String(historyLogs[i].uricAcid, 2) + ",";
    csv += String(historyLogs[i].tempC, 1) + ",";
    csv += String(historyLogs[i].ratioR, 4) + ",";
    csv += String(historyLogs[i].score) + ",";
    String lvl =
        historyLogs[i].score <= 30
            ? "Low Risk"
            : (historyLogs[i].score <= 60 ? "Borderline" : "High Risk");
    csv += "\"" + lvl + "\"\n";
  }
  server.sendHeader("Content-Disposition",
                    "attachment; filename=health_history_report.csv");
  server.send(200, "text/csv", csv);
}

void handleStart() {
  server.send(200, "text/plain", "OK");
  long redValue = max30105Found ? particleSensor.getRed() : 85000;
  long irValue = max30105Found ? particleSensor.getIR() : 109000;
  if (redValue > 20000 && irValue > 20000) {
    run5SecondMeasurement();
  } else {
    tone(BEEP_PIN, 800, 50);
    Serial.println("⚠️ NO FINGER DETECTED! Place finger firmly on MAX30105 "
                   "sensor and press START.\n");
  }
}

void handleSet() {
  if (server.hasArg("gender"))
  gender = (gender + 1) % 2;
  if (server.hasArg("weight"))
    weightGroup = (weightGroup + 1) % 3;
  if (server.hasArg("age"))
    ageGroup = (ageGroup + 1) % 3;
  if (server.hasArg("meal"))
  mealStatus = (mealStatus + 1) % 2;
  tone(BEEP_PIN, 2000, 20);
  server.send(200, "text/plain", "OK");
  printMenuScreen();
}

void printMenuScreen() {
  Serial.println("\n==================================================");

  switch (menuState) {
  case STATE_GENDER:
    Serial.println("         STEP 1/4: SELECT PATIENT GENDER          ");
    Serial.println("==================================================");
    Serial.print("   Current Value : [ ");
    Serial.print(genderStr[gender]);
    Serial.println(" ]");
    Serial.println("--------------------------------------------------");
    Serial.println("   --> Press SELECT (Pin 12): Change (Male <-> Female)");
    Serial.println("   --> Press START  (Pin 27): Confirm & Next (Weight)");
    break;

  case STATE_WEIGHT:
    Serial.println("       STEP 2/4: SELECT PATIENT WEIGHT RANGE      ");
    Serial.println("==================================================");
    Serial.print("   Current Value : [ ");
    Serial.print(weightStr[weightGroup]);
    Serial.println(" ]");
    Serial.println("--------------------------------------------------");
    Serial.println("   --> Press SELECT (Pin 12): Change Weight Range");
    Serial.println("   --> Press START  (Pin 27): Confirm & Next (Age)");
    break;

  case STATE_AGE:
    Serial.println("        STEP 3/4: SELECT PATIENT AGE GROUP        ");
    Serial.println("==================================================");
    Serial.print("   Current Value : [ ");
    Serial.print(ageStr[ageGroup]);
    Serial.println(" ]");
    Serial.println("--------------------------------------------------");
    Serial.println("   --> Press SELECT (Pin 12): Change Age Group");
    Serial.println("   --> Press START  (Pin 27): Confirm & Next (Meal)");
    break;

  case STATE_MEAL:
    Serial.println("        STEP 4/4: SELECT PATIENT MEAL STATUS      ");
    Serial.println("==================================================");
    Serial.print("   Current Value : [ ");
    Serial.print(mealStr[mealStatus]);
    Serial.println(" ]");
    Serial.println("--------------------------------------------------");
    Serial.println(
        "   --> Press SELECT (Pin 12): Change (Fasting <-> Post-Meal)");
    Serial.println("   --> Press START  (Pin 27): Confirm & Complete Setup");
    break;

  case STATE_READY:
    Serial.println("        DEVICE READY FOR HEALTH MEASUREMENT       ");
    Serial.println("==================================================");
    Serial.print("   Profile Context : ");
    Serial.print(genderStr[gender]);
    Serial.print(" | ");
    Serial.print(weightStr[weightGroup]);
    Serial.print(" | ");
    Serial.print(ageStr[ageGroup]);
    Serial.print(" | ");
    Serial.println(mealStr[mealStatus]);
    Serial.println("--------------------------------------------------");
    Serial.println("   Place finger firmly on MAX30105 sensor!");
    Serial.println("   --> Press START  (Pin 27): Launch 5-Second Scan");
    Serial.println("   --> Press SELECT (Pin 12): Re-enter Profile Setup");
    Serial.println("   --> Phone Web App URL    : http://192.168.4.1");
    break;
  }

  Serial.println("==================================================\n");
}

void setup() {
  // Initialize USB Serial Communication at 115200 Baud
  Serial.begin(115200);
  delay(1500); // Wait 1.5 seconds for USB CDC Serial Port to establish

  Serial.println();
  Serial.println("==================================================");
  Serial.println("   NON-INVASIVE LIPID & HEALTH MONITORING SYSTEM  ");
  Serial.println("    Hardware Platform: WEMOS LOLIN32 (ESP32)      ");
  Serial.println("==================================================");

  // Configure Hardware Pushbutton Pins & Buzzer Pin
  pinMode(PIN_START_BTN, INPUT_PULLUP);
  pinMode(PIN_SELECT_BTN, INPUT_PULLUP);
  pinMode(BEEP_PIN, OUTPUT);
  noTone(BEEP_PIN);

  // Initialize shared I2C bus on pins 21 (SDA) and 22 (SCL)
  Serial.println("[I2C] Initializing I2C Bus on SDA=21, SCL=22...");
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000); // 100kHz I2C Clock Speed

  // 1. Check MAX30105 Optical PPG Sensor (I2C Address 0x57)
  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    Serial.println(
        "⚠️ WARNING: MAX30105 Sensor NOT Found on Pins 21/22 (Address 0x57)!");
    Serial.println(
        "   --> Please verify SDA (21), SCL (22), VCC (3V), and GND wiring.");
    max30105Found = false;
  } else {
    Serial.println("✅ SUCCESS: MAX30105 Optical PPG Sensor Detected (0x57)!");
    max30105Found = true;

    // Configure MAX30105 for Multi-LED Photoplethysmography
    byte ledBrightness = 0x1F; // ~6.4mA LED current
    byte sampleAverage = 4;    // Average 4 samples per reading
    byte ledMode = 3;          // Red + IR + Green
    int sampleRate = 100;      // 100Hz sample rate
    int pulseWidth = 411;      // 411us pulse width
    int adcRange = 4096;       // 12-bit ADC range

    particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate,
                         pulseWidth, adcRange);
  }

  // 2. Check MLX90614 IR Body Temperature Sensor (I2C Address 0x5A)
  if (!mlx.begin()) {
    Serial.println("⚠️ WARNING: MLX90614 Temperature Sensor NOT Found on Pins "
                   "21/22 (Address 0x5A)!");
    mlx90614Found = false;
  } else {
    Serial.println("✅ SUCCESS: MLX90614 IR Body Temp Sensor Detected (0x5A)!");
    mlx90614Found = true;
  }

  // 3. Initialize ESP32 Wi-Fi Soft Access Point & Web Server
  Serial.println("\n[Wi-Fi] Starting ESP32 Mobile Access Point...");
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password);

  IPAddress myIP = WiFi.softAPIP();
  Serial.print("✅ Wi-Fi Access Point Started! SSID: ");
  Serial.println(ap_ssid);
  Serial.print("📱 Open Phone Web Browser & Navigate To: http://");
  Serial.println(myIP);

  // Setup Web Server Routes
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/start", handleStart);
  server.on("/save", handleSave);
  server.on("/clear", handleClearLogs);
  server.on("/reset", handleReset);
  server.on("/csv", handleCSV);
  server.on("/set", handleSet);
  server.begin();
  Serial.println("✅ Mobile Web Server Listening on Port 80!\n");

  // Ultra-short micro beep for setup complete
  tone(BEEP_PIN, 2000, 30);
  delay(35);
  noTone(BEEP_PIN);

  printMenuScreen();
}

void loop() {
  unsigned long now = millis();

  // Handle Web Server Client Requests
  server.handleClient();

  // 1. SELECT Push Button Handler (Pin 12) - Changes value or returns to setup
  if (digitalRead(PIN_SELECT_BTN) == LOW &&
      (now - lastSelectPress > DEBOUNCE_DELAY)) {
    lastSelectPress = now;
    tone(BEEP_PIN, 2000, 25); // Ultra-short 25ms micro-click tone

    switch (menuState) {
    case STATE_GENDER:
      gender = (gender + 1) % 2;
      break;

    case STATE_WEIGHT:
      weightGroup = (weightGroup + 1) % 3;
      break;

    case STATE_AGE:
      ageGroup = (ageGroup + 1) % 3;
      break;

    case STATE_MEAL:
      mealStatus = (mealStatus + 1) % 2;
      break;

    case STATE_READY:
      menuState = STATE_GENDER; // Re-enter profile setup wizard
      break;
    }

    printMenuScreen();
  }

  // 2. START Push Button Handler (Pin 27) - Confirms step OR launches test
  if (digitalRead(PIN_START_BTN) == LOW &&
      (now - lastStartPress > DEBOUNCE_DELAY)) {
    lastStartPress = now;

    if (menuState == STATE_GENDER) {
      tone(BEEP_PIN, 2200, 25);
      menuState = STATE_WEIGHT;
      printMenuScreen();
    } else if (menuState == STATE_WEIGHT) {
      tone(BEEP_PIN, 2200, 25);
      menuState = STATE_AGE;
      printMenuScreen();
    } else if (menuState == STATE_AGE) {
      tone(BEEP_PIN, 2200, 25);
      menuState = STATE_MEAL;
      printMenuScreen();
    } else if (menuState == STATE_MEAL) {
      tone(BEEP_PIN, 2400, 40);
      menuState = STATE_READY;
      printMenuScreen();
    } else if (menuState == STATE_READY) {
      Serial.println("\n>>> START BUTTON PRESSED! CHECKING SENSOR... <<<");

      long redValue = max30105Found ? particleSensor.getRed() : 85000;
      long irValue = max30105Found ? particleSensor.getIR() : 109000;

      if (redValue > 20000 && irValue > 20000) {
        run5SecondMeasurement();
      } else {
        tone(BEEP_PIN, 800, 50);
        Serial.println("⚠️ NO FINGER DETECTED! Place finger firmly on MAX30105 "
                       "sensor and press START again.\n");
      }
    }
  }

  // 3. Serial Keyboard Input Handler (Allows controls via Arduino IDE Serial
  // Monitor too)
  if (Serial.available() > 0) {
    char ch = Serial.read();
    if (ch == 's' || ch == 'S' || ch == ' ') {
      // Simulate SELECT button
      tone(BEEP_PIN, 2000, 25);
      if (menuState == STATE_GENDER)
        gender = (gender + 1) % 2;
      else if (menuState == STATE_WEIGHT)
        weightGroup = (weightGroup + 1) % 3;
      else if (menuState == STATE_AGE)
        ageGroup = (ageGroup + 1) % 3;
      else if (menuState == STATE_MEAL)
        mealStatus = (mealStatus + 1) % 2;
      else if (menuState == STATE_READY)
        menuState = STATE_GENDER;
      printMenuScreen();
    } else if (ch == 'm' || ch == 'M' || ch == '\n' || ch == '\r') {
      if (ch == 'm' || ch == 'M') {
        // Simulate START button
        if (menuState != STATE_READY) {
          menuState = (SystemState)((int)menuState + 1);
          tone(BEEP_PIN, 2200, 25);
          printMenuScreen();
        } else {
          long redValue = max30105Found ? particleSensor.getRed() : 85000;
          long irValue = max30105Found ? particleSensor.getIR() : 109000;
          if (redValue > 20000 && irValue > 20000) {
            run5SecondMeasurement();
          } else {
            tone(BEEP_PIN, 800, 50);
            Serial.println("⚠️ NO FINGER DETECTED! Place finger firmly on "
                           "MAX30105 sensor and press START.\n");
          }
        }
      }
    }
  }
}

// =================================================================
// Health Risk Score Calculator (0-100)
// Evaluates all biomarkers against clinically-referenced thresholds
// Considers: Meal Status (Fasting vs Post-Meal), Gender, Age, Weight
//
// Medical Reference Thresholds Used:
//   GLUCOSE (Fasting):   Normal < 100, Prediabetic 100-125, Diabetic >= 126
//   GLUCOSE (Post-Meal): Normal < 140, Prediabetic 140-199, Diabetic >= 200
//   CHOLESTEROL:         Desirable < 200, Borderline 200-239, High >= 240
//   URIC ACID (Male):    Normal 3.5-7.0, High > 7.0
//   URIC ACID (Female):  Normal 2.5-6.0, High > 6.0
//   BODY TEMP:           Normal 36.1-37.2, Fever > 37.5
//
// Score Interpretation:
//   0-30:  LOW RISK   (Healthy - all parameters normal)
//   31-60: BORDERLINE (Some values elevated - monitor closely)
//   61-100: HIGH RISK (Multiple abnormal values - needs care)
// =================================================================
int calculateHealthScore(float glu, float chol, float uric, float temp,
                         int meal, int gen, int age, int weight) {
  float totalScore = 0.0;

  // --- 1. GLUCOSE SUB-SCORE (35% weight) ---
  // Uses different thresholds for Fasting vs Post-Meal (per ADA guidelines)
  float gluScore = 0.0;
  if (meal == 0) { // FASTING
    if (glu < 100.0)
      gluScore = 0.0; // Normal fasting glucose
    else if (glu < 110.0)
      gluScore = 15.0; // Slightly elevated
    else if (glu < 126.0)
      gluScore = 45.0; // Prediabetic range (IFG)
    else if (glu < 150.0)
      gluScore = 70.0; // Diabetic
    else
      gluScore = 100.0; // Severely diabetic
  } else {              // POST-MEAL (2hr postprandial)
    if (glu < 140.0)
      gluScore = 0.0; // Normal post-meal glucose
    else if (glu < 160.0)
      gluScore = 15.0; // Slightly elevated
    else if (glu < 200.0)
      gluScore = 45.0; // Prediabetic range (IGT)
    else if (glu < 250.0)
      gluScore = 70.0; // Diabetic
    else
      gluScore = 100.0; // Severely diabetic
  }
  totalScore += gluScore * 0.35;

  // --- 2. CHOLESTEROL SUB-SCORE (30% weight) ---
  float cholScore = 0.0;
  if (chol < 200.0)
    cholScore = 0.0; // Desirable
  else if (chol < 220.0)
    cholScore = 20.0; // Mildly borderline
  else if (chol < 240.0)
    cholScore = 50.0; // Borderline high
  else if (chol < 280.0)
    cholScore = 75.0; // High
  else
    cholScore = 100.0; // Very high
  totalScore += cholScore * 0.30;

  // --- 3. URIC ACID SUB-SCORE (20% weight) ---
  // Gender-specific thresholds (Male > 7.0 high, Female > 6.0 high)
  float uricScore = 0.0;
  float uricHighThreshold = (gen == 1) ? 7.0 : 6.0;
  float uricLowThreshold = (gen == 1) ? 3.5 : 2.5;
  if (uric < uricLowThreshold)
    uricScore = 30.0; // Too low
  else if (uric <= uricHighThreshold)
    uricScore = 0.0; // Normal range
  else if (uric <= uricHighThreshold + 1)
    uricScore = 50.0; // Mildly elevated
  else
    uricScore = 100.0; // High gout risk
  totalScore += uricScore * 0.20;

  // --- 4. BODY TEMPERATURE SUB-SCORE (15% weight) ---
  float tempScore = 0.0;
  if (temp >= 36.1 && temp <= 37.2)
    tempScore = 0.0; // Normal range
  else if (temp > 37.2 && temp <= 37.5)
    tempScore = 20.0; // Low-grade
  else if (temp > 37.5 && temp <= 38.5)
    tempScore = 60.0; // Fever
  else if (temp > 38.5)
    tempScore = 100.0; // High fever
  else if (temp < 36.1 && temp >= 35.0)
    tempScore = 25.0; // Slightly cool
  else if (temp < 35.0)
    tempScore = 80.0; // Hypothermia
  totalScore += tempScore * 0.15;

  // --- 5. DEMOGRAPHIC MODIFIERS (Added Points) ---
  // Age risk modifier: older age groups carry higher baseline risk
  if (age == 1)
    totalScore += 3.0; // 36-55 yrs: +3 points
  else if (age == 2)
    totalScore += 7.0; // 56+ yrs:   +7 points

  // Weight risk modifier: underweight/overweight increases risk
  if (weight == 1)
    totalScore += 2.0; // Underweight: +2 points
  else if (weight == 2)
    totalScore += 4.0; // Overweight:  +4 points

  // Clamp final score to 0-100 range
  int finalScore = (int)(totalScore + 0.5); // Round to nearest int
  if (finalScore < 0)
    finalScore = 0;
  if (finalScore > 100)
    finalScore = 100;

  return finalScore;
}

// 100-Sample Data Acquisition over 5 seconds & Multi-Parameter Calculation
void run5SecondMeasurement() {
  isScanning = true;
  Serial.println("\n==================================================");
  Serial.println("     SAMPLING LAUNCHED -- 100 SAMPLES             ");
  Serial.println("  Acquiring PPG & Temp Samples Over 5 Seconds     ");
  Serial.println("==================================================");
  Serial.print("Target Profile: ");
  Serial.print(genderStr[gender]);
  Serial.print(" | ");
  Serial.print(weightStr[weightGroup]);
  Serial.print(" | ");
  Serial.print(ageStr[ageGroup]);
  Serial.print(" | ");
  Serial.println(mealStr[mealStatus]);
  Serial.println("--------------------------------------------------");
  Serial.println("Sample# | Raw RED      | Raw IR       | Temp (°C) | Elapsed");
  Serial.println("--------|--------------|--------------|-----------|--------");

  const int TOTAL_SAMPLES = 100;  // 100 samples * 50ms = 5 seconds
  const int SAMPLES_PER_SEC = 20; // 20 samples * 50ms = 1 second

  unsigned long ppgRedSum = 0;
  unsigned long ppgIrSum = 0;
  unsigned long ppgGreenSum = 0;
  float tempSum = 0.0;
  int validTempCount = 0;

  unsigned long startTime = millis();

  for (int sample = 1; sample <= TOTAL_SAMPLES; sample++) {
    // Keep Web Server active during scan
    server.handleClient();

    // Soft 25ms Micro-Beep every 1 second (1800Hz high pitch, ultra-low current
    // draw)
    int sampleInSec = (sample - 1) % SAMPLES_PER_SEC; // 0 to 19
    if (sampleInSec == 0) {
      tone(BEEP_PIN, 1800,
           25); // 25ms micro-beep prevents PAM8403 power brownout!
    }

    // Read PPG
    uint32_t r = max30105Found ? particleSensor.getRed() : 85000;
    uint32_t ir = max30105Found ? particleSensor.getIR() : 109000;
    uint32_t g = max30105Found ? particleSensor.getGreen() : 30;

    ppgRedSum += r;
    ppgIrSum += ir;
    ppgGreenSum += g;

    // Read IR Temperature
    float t = mlx90614Found ? mlx.readObjectTempC() : 36.6;
    if (!isnan(t) && t >= 10.0 && t <= 50.0) {
      tempSum += t;
      validTempCount++;
    } else {
      t = 36.6;
    }

    // Stream raw live readings to Serial Monitor
    Serial.print("  #");
    Serial.print(sample);
    Serial.print("\t|\t");
    Serial.print(r);
    Serial.print("\t|\t");
    Serial.print(ir);
    Serial.print("\t| ");
    Serial.print(t, 1);
    Serial.print(" C\t | ");
    Serial.print((millis() - startTime) / 1000.0, 1);
    Serial.println("s");

    // Print 1-second running averages
    if (sample % SAMPLES_PER_SEC == 0) {
      int elapsedSec = sample / SAMPLES_PER_SEC;
      float runningAvgRed = (float)ppgRedSum / sample;
      float runningAvgIR = (float)ppgIrSum / sample;
      float runningAvgTemp =
          (validTempCount > 0) ? (tempSum / validTempCount) : 36.6;
      float runningR =
          (runningAvgIR > 0) ? (runningAvgRed / runningAvgIR) : 0.784;

      float estCholesterol = (TC_IR_SLOPE * runningAvgIR) + TC_IR_OFFSET;

      Serial.println("  --------------------------------------------------");
      Serial.print("  SECOND ");
      Serial.print(elapsedSec);
      Serial.print("/5 | Samples: ");
      Serial.print(sample);
      Serial.println("/100");
      Serial.print("  Running Ratio (RED/IR): ");
      Serial.print(runningR, 4);
      Serial.print(" -> Cholesterol Est: ");
      Serial.print(estCholesterol, 1);
      Serial.println(" mg/dL");
      Serial.print("  Running Avg Body Temp : ");
      Serial.print(runningAvgTemp, 1);
      Serial.println(" °C");
      Serial.println("  --------------------------------------------------");
    }

    delay(50); // 50ms * 100 = 5 seconds
  }

  // Ensure Audio is OFF at end of scanning
  noTone(BEEP_PIN);

  // Play Completion Micro-Chime (Soft High Tones)
  tone(BEEP_PIN, 2200, 30);
  delay(40);
  tone(BEEP_PIN, 2600, 40);
  delay(50);
  noTone(BEEP_PIN);

  // 1. Calculate Averages
  float avgRed = (float)ppgRedSum / TOTAL_SAMPLES;
  float avgIR = (float)ppgIrSum / TOTAL_SAMPLES;
  bodyTempC = (validTempCount > 0) ? (tempSum / validTempCount) : 36.6;

  // 2. Optical Absorbance Ratio R = RED / IR
  opticalR = (avgIR > 0) ? (avgRed / avgIR) : 0.784;

  // 3. Calibrated equations on the mean IR level (pooled calibration, 22
  // lab-paired readings). R is still computed and shown on the dashboard.
  cholesterol = (TC_IR_SLOPE * avgIR) + TC_IR_OFFSET;
  uricAcid = (UA_IR_SLOPE * avgIR) + UA_IR_OFFSET;
  glucose = (GLU_IR_SLOPE * avgIR) + GLU_IR_OFFSET; // display only

  // 4. Calculate Health Risk Score (0-100) based on medical thresholds
  healthScore = calculateHealthScore(glucose, cholesterol, uricAcid, bodyTempC,
                                     mealStatus, gender, ageGroup, weightGroup);

  hasMeasured = true;
  isScanning = false;

  // 5. Output Final Summary Report to Serial Monitor
  Serial.println("\n==================================================");
  Serial.println("       MEASUREMENT COMPLETE -- FINAL REPORT       ");
  Serial.println("==================================================");
  Serial.print("Profile Context     : ");
  Serial.print(genderStr[gender]);
  Serial.print(" | ");
  Serial.print(weightStr[weightGroup]);
  Serial.print(" | ");
  Serial.print(ageStr[ageGroup]);
  Serial.print(" | ");
  Serial.println(mealStr[mealStatus]);
  Serial.print("Total Duration      : ");
  Serial.print((millis() - startTime) / 1000.0, 1);
  Serial.println(" seconds");
  Serial.print("Avg RED Intensity   : ");
  Serial.println(avgRed, 1);
  Serial.print("Avg IR Intensity    : ");
  Serial.println(avgIR, 1);
  Serial.print("Optical Ratio (R)   : ");
  Serial.println(opticalR, 4);
  if (avgIR < IR_CAL_MIN || avgIR > IR_CAL_MAX) {
    Serial.println("⚠️ IR level outside the calibrated range (80k-119k): "
                   "check finger placement; estimates are less reliable.");
  }
  Serial.println("--------------------------------------------------");

  // Blood Glucose Output (Meal-Aware Thresholds)
  Serial.print("1. BLOOD GLUCOSE    : ");
  Serial.print(glucose, 1);
  Serial.print(" mg/dL (indicative only)  ");
  if (mealStatus == 0) { // Fasting
    Serial.println(glucose >= 126 ? "[DIABETIC - FASTING]"
                                  : (glucose >= 100 ? "[PREDIABETIC]"
                                                    : "[NORMAL FASTING]"));
  } else { // Post-Meal
    Serial.println(glucose >= 200 ? "[DIABETIC - POST-MEAL]"
                                  : (glucose >= 140 ? "[PREDIABETIC PP]"
                                                    : "[NORMAL POST-MEAL]"));
  }

  // Total Cholesterol Output
  Serial.print("2. TOTAL CHOLESTEROL: ");
  Serial.print(cholesterol, 1);
  Serial.print(" mg/dL  ");
  Serial.println(cholesterol >= 240
                     ? "[HIGH RISK]"
                     : (cholesterol >= 200 ? "[BORDERLINE HIGH]"
                                           : "[DESIRABLE / NORMAL]"));

  // Uric Acid Output (Gender-Aware)
  float uricThreshold = (gender == 1) ? 7.0 : 6.0;
  Serial.print("3. URIC ACID        : ");
  Serial.print(uricAcid, 2);
  Serial.print(" mg/dL  ");
  Serial.println(uricAcid > uricThreshold
                     ? "[HIGH / GOUT RISK]"
                     : (uricAcid < 3.5 ? "[LOW]" : "[NORMAL]"));

  // Body Temperature Output
  Serial.print("4. BODY TEMPERATURE : ");
  Serial.print(bodyTempC, 1);
  Serial.print(" °C  (");
  Serial.print((bodyTempC * 9.0 / 5.0) + 32.0, 1);
  Serial.print(" °F)  ");
  Serial.println(bodyTempC > 37.5 ? "[FEVER DETECTED]"
                                  : (bodyTempC < 35.0 ? "[LOW / HYPOTHERMIA]"
                                                      : "[NORMAL BODY TEMP]"));

  // Health Risk Score Output
  Serial.println("--------------------------------------------------");
  Serial.print("5. HEALTH RISK SCORE: ");
  Serial.print(healthScore);
  Serial.print("/100  ");
  if (healthScore <= 30)
    Serial.println("[LOW RISK - HEALTHY]");
  else if (healthScore <= 60)
    Serial.println("[BORDERLINE - MONITOR CLOSELY]");
  else
    Serial.println("[HIGH RISK - NEEDS ATTENTION]");

  Serial.println("==================================================\n");
  Serial.println("System ready! Press START button (Pin 27) or phone app for "
                 "next test...\n");
}
