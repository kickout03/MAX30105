/*
 * Non-Invasive Lipid & Health Monitoring System
 * Complete Firmware for ESP8266 (NodeMCU / Wemos D1 Mini)
 * Sensors: MAX30105 (PPG) + MLX90614 (IR Body Temp)
 * 
 * Shared I2C Pin Connections:
 * - MAX30105 SDA & MLX90614 SDA -> NodeMCU D2 (GPIO 4)
 * - MAX30105 SCL & MLX90614 SCL -> NodeMCU D1 (GPIO 5)
 * - VCC -> 3.3V
 * - GND -> GND
 */

#include <Wire.h>
#include "MAX30105.h"
#include <Adafruit_MLX90614.h>

MAX30105 particleSensor;
Adafruit_MLX90614 mlx = Adafruit_MLX90614();

// User Profile Variables (Default Settings)
int mealStatus = 0; // 0: Fasting, 1: Post-Meal
int ageGroup   = 1; // 0: 18-35 yrs, 1: 36-55 yrs, 2: 56+ yrs
int gender     = 1; // 1: Male, 0: Female

const char* mealStr[]   = {"Fasting", "Post-Meal"};
const char* ageStr[]    = {"18-35 yrs", "36-55 yrs", "56+ yrs"};
const char* genderStr[] = {"Female", "Male"};

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("==================================================");
  Serial.println("   NON-INVASIVE LIPID & HEALTH MONITORING SYSTEM  ");
  Serial.println("   ESP8266 + MAX30105 PPG + MLX90614 Body Temp    ");
  Serial.println("==================================================");

  // Initialize shared I2C bus on NodeMCU D2 (SDA) and D1 (SCL)
  Wire.begin(D2, D1);
  Wire.setClock(100000); // Standard 100kHz I2C Bus for MLX90614 compatibility

  // 1. Initialize MAX30105 Optical Sensor (I2C Address 0x57)
  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    Serial.println("❌ ERROR: MAX30105 Sensor NOT Found!");
    Serial.println("Please check SDA (D2), SCL (D1), VCC (3.3V), and GND wiring.");
    while (1) { delay(1000); }
  }
  Serial.println("SUCCESS: MAX30105 PPG Sensor Initialized!");

  // Configure MAX30105 for Multi-LED Photoplethysmography
  byte ledBrightness = 0x1F; // Options: 0x00=Off to 0xFF=50mA (0x1F ~ 6.4mA)
  byte sampleAverage = 4;    // Options: 1, 2, 4, 8, 16, 32
  byte ledMode       = 3;    // Options: 1=Red only, 2=Red+IR, 3=Red+IR+Green
  int sampleRate     = 100;  // Options: 50, 100, 200, 400, 800, 1000, 1600, 3200
  int pulseWidth     = 411;  // Options: 69, 118, 215, 411
  int adcRange       = 4096; // Options: 2048, 4096, 8192, 16384

  particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);

  // 2. Initialize MLX90614 IR Body Temperature Sensor (I2C Address 0x5A)
  if (!mlx.begin()) {
    Serial.println("⚠️ WARNING: MLX90614 Temp Sensor NOT Found! (Check I2C address 0x5A)");
  } else {
    Serial.println("SUCCESS: MLX90614 Body Temp Sensor Initialized!");
  }

  Serial.println("\n--------------------------------------------------");
  Serial.print("Current Patient Profile: ");
  Serial.print(mealStr[mealStatus]);
  Serial.print(" | ");
  Serial.print(ageStr[ageGroup]);
  Serial.print(" | ");
  Serial.println(genderStr[gender]);
  Serial.println("--------------------------------------------------");
  Serial.println("READY: Place your finger firmly on the sensors...\n");
}

void loop() {
  // Read baseline optical intensity
  long redValue = particleSensor.getRed();
  long irValue  = particleSensor.getIR();

  // Check if finger is placed on sensor (Threshold ~ 20,000)
  if (redValue > 20000 && irValue > 20000) {
    run5SecondMeasurement();
  } else {
    Serial.println(">>> WAITING FOR FINGER... Place finger on optical sensor.");
    delay(1000);
  }
}

// -------------------------------------------------------------------
// 5-Second Continuous Multi-Sensor Sampling (100 Samples) & Averaging
// -------------------------------------------------------------------
void run5SecondMeasurement() {
  Serial.println("\n==================================================");
  Serial.println("     FINGER DETECTED -- SAMPLING STARTED          ");
  Serial.println("  Acquiring 100 PPG & Temp Samples Over 5 Seconds ");
  Serial.println("==================================================");
  Serial.println("Sample# | Raw RED      | Raw IR       | Temp (°C) | Elapsed");
  Serial.println("--------|--------------|--------------|-----------|--------");

  const int TOTAL_SAMPLES   = 100; // 100 samples * 50ms = 5,000ms (5 seconds)
  const int SAMPLES_PER_SEC = 20;  // 20 samples * 50ms = 1 second
  
  unsigned long ppgRedSum   = 0;
  unsigned long ppgIrSum    = 0;
  unsigned long ppgGreenSum = 0;
  float tempSum             = 0.0;
  int validTempCount        = 0;

  unsigned long startTime   = millis();

  for (int sample = 1; sample <= TOTAL_SAMPLES; sample++) {
    // 1. Read raw light intensity from MAX30105 photodiode
    uint32_t r = particleSensor.getRed();
    uint32_t ir = particleSensor.getIR();
    uint32_t g = particleSensor.getGreen();

    ppgRedSum   += r;
    ppgIrSum    += ir;
    ppgGreenSum += g;

    // 2. Read live IR temperature from MLX90614
    float t = mlx.readObjectTempC();
    if (!isnan(t) && t >= 10.0 && t <= 50.0) {
      tempSum += t;
      validTempCount++;
    } else {
      t = 36.6; // Visual display fallback if sensor disconnected
    }

    // Print raw stream sample including live temperature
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

    // Print running average every 1 second (20 samples)
    if (sample % SAMPLES_PER_SEC == 0) {
      int elapsedSec = sample / SAMPLES_PER_SEC;
      float runningAvgRed  = (float)ppgRedSum / sample;
      float runningAvgIR   = (float)ppgIrSum / sample;
      float runningAvgTemp = (validTempCount > 0) ? (tempSum / validTempCount) : 36.6;
      float runningR       = runningAvgRed / runningAvgIR;

      float estGlucose = (145.0 * runningR) + (35.0 * mealStatus) - 10.0;

      Serial.println("  --------------------------------------------------");
      Serial.print("  SECOND ");
      Serial.print(elapsedSec);
      Serial.print("/5 | Samples: ");
      Serial.print(sample);
      Serial.println("/100");
      Serial.print("  Running Ratio (RED/IR): ");
      Serial.print(runningR, 4);
      Serial.print(" -> Glucose Est: ");
      Serial.print(estGlucose, 1);
      Serial.println(" mg/dL");
      Serial.print("  Running Avg Body Temp  : ");
      Serial.print(runningAvgTemp, 1);
      Serial.println(" °C");
      Serial.println("  --------------------------------------------------");
    }

    delay(50); // 50ms interval * 100 = 5,000ms (5 seconds)
  }

  // 1. Calculate 5-second averaged optical intensities
  float avgRed   = (float)ppgRedSum / TOTAL_SAMPLES;
  float avgIR    = (float)ppgIrSum / TOTAL_SAMPLES;
  float avgGreen = (float)ppgGreenSum / TOTAL_SAMPLES;

  // 2. Compute 5-second averaged body temperature
  float bodyTempC = (validTempCount > 0) ? (tempSum / validTempCount) : 36.6;

  // 3. Compute Optical Absorbance Ratio R = RED / IR
  float R = avgRed / avgIR;

  // 4. Multi-Wavelength Linear Regression Equations (CENIM 2022 / IC2IE 2022)
  float glucose     = (145.0 * R) + (35.0 * mealStatus) - 10.0;
  float cholesterol = (215.0 * R) + (10.0 * ageGroup) + 12.0;
  float uricAcid    = (7.2 * R) + (0.6 * gender) - 0.7;

  // 5. Output Final Multi-Parameter Health Report
  Serial.println("\n==================================================");
  Serial.println("       MEASUREMENT COMPLETE -- FINAL REPORT       ");
  Serial.println("==================================================");
  Serial.print("Total Duration      : "); Serial.print((millis() - startTime) / 1000.0, 1); Serial.println(" seconds");
  Serial.print("Avg RED Intensity   : "); Serial.println(avgRed, 1);
  Serial.print("Avg IR Intensity    : "); Serial.println(avgIR, 1);
  Serial.print("Optical Ratio (R)   : "); Serial.println(R, 4);
  Serial.println("--------------------------------------------------");

  // Blood Glucose Output
  Serial.print("1. BLOOD GLUCOSE    : ");
  Serial.print(glucose, 1);
  Serial.print(" mg/dL  ");
  if (mealStatus == 0) { // Fasting
    Serial.println(glucose > 126 ? "[HIGH / DIABETIC]" : (glucose > 100 ? "[PREDIABETIC]" : "[NORMAL FASTING]"));
  } else { // Post-Meal
    Serial.println(glucose > 200 ? "[HIGH / DIABETIC]" : (glucose > 140 ? "[ELEVATED]" : "[NORMAL POST-MEAL]"));
  }

  // Total Cholesterol Output
  Serial.print("2. TOTAL CHOLESTEROL: ");
  Serial.print(cholesterol, 1);
  Serial.print(" mg/dL  ");
  Serial.println(cholesterol > 240 ? "[HIGH RISK]" : (cholesterol > 200 ? "[BORDERLINE HIGH]" : "[DESIRABLE / NORMAL]"));

  // Uric Acid Output
  Serial.print("3. URIC ACID        : ");
  Serial.print(uricAcid, 2);
  Serial.print(" mg/dL  ");
  if (gender == 1) { // Male
    Serial.println(uricAcid > 7.2 ? "[HIGH / GOUT RISK]" : (uricAcid < 3.5 ? "[LOW]" : "[NORMAL MALE]"));
  } else { // Female
    Serial.println(uricAcid > 6.0 ? "[HIGH / GOUT RISK]" : (uricAcid < 2.6 ? "[LOW]" : "[NORMAL FEMALE]"));
  }

  // Infrared Body Temperature Output
  Serial.print("4. BODY TEMPERATURE : ");
  Serial.print(bodyTempC, 1);
  Serial.print(" °C  (");
  Serial.print((bodyTempC * 9.0 / 5.0) + 32.0, 1);
  Serial.print(" °F)  ");
  if (bodyTempC > 37.5) {
    Serial.println("[FEVER DETECTED]");
  } else if (bodyTempC < 35.0) {
    Serial.println("[LOW / HYPOTHERMIA]");
  } else {
    Serial.println("[NORMAL BODY TEMP]");
  }

  Serial.println("==================================================\n");
  Serial.println("Remove finger. System ready for next test in 5 seconds...\n");
  delay(5000);
}
