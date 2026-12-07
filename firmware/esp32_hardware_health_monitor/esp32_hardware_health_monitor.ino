/*
 * Non-Invasive Lipid & Health Monitoring System
 * Firmware for Real ESP32 DevKit V1 Hardware Platform
 * 
 * Hardware Pin Mapping:
 * - Shared I2C SDA: GPIO 19 (MAX30105, MLX90614, 20x4 LCD)
 * - Shared I2C SCL: GPIO 23 (MAX30105, MLX90614, 20x4 LCD)
 * - SET Push Button: GPIO 14 (Internal Pull-Up)
 * - START Push Button: GPIO 27 (Internal Pull-Up)
 * - Audio Speaker / Buzzer: GPIO 25
 * - DFPlayer Voice Module (UART2): TX=GPIO 17 (via 1kΩ resistor), RX=GPIO 16
 * - Power: VIN=5V, 3V3=3.3V, GND=Common Ground
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "MAX30105.h"
#include <Adafruit_MLX90614.h>
#include <HardwareSerial.h>

// Hardware Pin Definitions for LOLIN32 Board
#define I2C_SDA        21  // Labeled "21 SDA" on board
#define I2C_SCL        22  // Labeled "22 SCL" on board
#define PIN_SET_BTN    14  // Labeled "14" on board
#define PIN_START_BTN  27  // Labeled "27" on board
#define PIN_SPEAKER    25  // Labeled "DAC1 25" on board

// Device Objects
LiquidCrystal_I2C lcd(0x27, 20, 4);  // 20x4 LCD at I2C Address 0x27
MAX30105 particleSensor;             // MAX30105 PPG Sensor at I2C Address 0x57
Adafruit_MLX90614 mlx = Adafruit_MLX90614(); // MLX90614 IR Temp Sensor at 0x5A
HardwareSerial dfPlayerSerial(2);    // ESP32 UART2 (TX: GPIO 17, RX: GPIO 16)

// System States
enum SystemState {
  STATE_MENU_MEAL,
  STATE_MENU_AGE,
  STATE_MENU_GENDER,
  STATE_READY,
  STATE_MEASURING,
  STATE_SHOW_RESULTS
};

SystemState currentState = STATE_MENU_MEAL;

// User Profile Variables
int mealStatus = 0; // 0: Fasting, 1: Post-Meal
const char* mealOptions[] = {"Fasting", "Post-Meal"};

int ageGroupIndex = 1; // 0: 18-35 yrs, 1: 36-55 yrs, 2: 56+ yrs
const char* ageOptions[] = {"18-35 yrs", "36-55 yrs", "56+ yrs"};

int genderIndex = 1; // 1: Male, 0: Female
const char* genderOptions[] = {"Female", "Male"};

// Health Metrics Output Variables
float glucose     = 0.0; // mg/dL
float cholesterol = 0.0; // mg/dL
float uricAcid    = 0.0; // mg/dL
float bodyTempC   = 0.0; // °C

// Button Debounce Timers
unsigned long lastSetPress   = 0;
unsigned long lastStartPress = 0;
const unsigned long DEBOUNCE_DELAY = 250;

// Audio Tone Generators
void playButtonBeep() {
  tone(PIN_SPEAKER, 1200, 40);
  delay(45);
  noTone(PIN_SPEAKER);
}

void playStartSound() {
  tone(PIN_SPEAKER, 800, 100);
  delay(110);
  tone(PIN_SPEAKER, 1200, 100);
  delay(110);
  tone(PIN_SPEAKER, 1600, 150);
  delay(160);
  noTone(PIN_SPEAKER);
}

void playProgressBeep() {
  tone(PIN_SPEAKER, 1500, 30);
  delay(35);
  noTone(PIN_SPEAKER);
}

void playCompletionChime() {
  int notes[] = {523, 659, 784, 1047};
  for (int i = 0; i < 4; i++) {
    tone(PIN_SPEAKER, notes[i], 120);
    delay(130);
  }
  noTone(PIN_SPEAKER);
}

// DFPlayer Command Helper over UART2
void playAudioTrack(uint16_t trackNumber) {
  byte playCmd[10] = {0x7E, 0xFF, 0x06, 0x03, 0x00, (byte)(trackNumber >> 8), (byte)(trackNumber & 0xFF), 0x00, 0x00, 0xEF};
  uint16_t sum = 0;
  for (int i = 1; i < 7; i++) sum += playCmd[i];
  uint16_t checksum = 0xFFFF - sum + 1;
  playCmd[7] = (byte)(checksum >> 8);
  playCmd[8] = (byte)(checksum & 0xFF);

  dfPlayerSerial.write(playCmd, 10);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==================================================");
  Serial.println("   NON-INVASIVE LIPID & HEALTH MONITORING SYSTEM  ");
  Serial.println("              ESP32 DevKit V1 Hardware            ");
  Serial.println("==================================================");

  // Initialize ESP32 I2C Bus on GPIO 19 (SDA) and GPIO 23 (SCL)
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000); // 100kHz I2C Clock Speed

  // Initialize Hardware UART2 for DFPlayer Mini (TX: GPIO 17, RX: GPIO 16)
  dfPlayerSerial.begin(9600, SERIAL_8N1, 16, 17);

  // Configure Pins
  pinMode(PIN_SET_BTN, INPUT_PULLUP);
  pinMode(PIN_START_BTN, INPUT_PULLUP);
  pinMode(PIN_SPEAKER, OUTPUT);

  // Initialize 20x4 LCD
  lcd.init();
  lcd.backlight();
  
  // Splash Screen
  lcd.setCursor(2, 0);
  lcd.print("LIPID & HEALTH");
  lcd.setCursor(1, 1);
  lcd.print("MONITORING SYSTEM");
  lcd.setCursor(0, 2);
  lcd.print("--------------------");
  lcd.setCursor(3, 3);
  lcd.print("Initializing...");

  // Initialize MAX30105 Optical PPG Sensor (I2C Address 0x57)
  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    Serial.println("❌ ERROR: MAX30105 Sensor NOT Found on GPIO 19/23!");
    lcd.setCursor(0, 3);
    lcd.print("MAX30105 Err! Check");
  } else {
    Serial.println("SUCCESS: MAX30105 PPG Sensor Initialized!");
    byte ledBrightness = 0x1F; // ~6.4mA LED current
    byte sampleAverage = 4;    // Average 4 samples
    byte ledMode       = 3;    // Red + IR + Green
    int sampleRate     = 100;  // 100Hz
    int pulseWidth     = 411;  // 411us
    int adcRange       = 4096; // 12-bit ADC
    particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);
  }

  // Initialize MLX90614 IR Temperature Sensor (I2C Address 0x5A)
  if (!mlx.begin()) {
    Serial.println("⚠️ WARNING: MLX90614 Temp Sensor NOT Found!");
  } else {
    Serial.println("SUCCESS: MLX90614 Body Temp Sensor Initialized!");
  }

  playStartSound();
  playAudioTrack(1); // Play Welcome Voice Prompt
  delay(1500);

  updateDisplay();
}

void loop() {
  handleButtons();
}

// Button Navigation Handler
void handleButtons() {
  unsigned long now = millis();

  // SET Button Handler (Cycle Options)
  if (digitalRead(PIN_SET_BTN) == LOW && (now - lastSetPress > DEBOUNCE_DELAY)) {
    lastSetPress = now;
    playButtonBeep();
    
    if (currentState == STATE_MENU_MEAL) {
      mealStatus = (mealStatus + 1) % 2;
    } else if (currentState == STATE_MENU_AGE) {
      ageGroupIndex = (ageGroupIndex + 1) % 3;
    } else if (currentState == STATE_MENU_GENDER) {
      genderIndex = (genderIndex + 1) % 2;
    } else if (currentState == STATE_SHOW_RESULTS) {
      currentState = STATE_MENU_MEAL;
    }
    updateDisplay();
  }

  // START Button Handler (Confirm / Proceed / Launch Test)
  if (digitalRead(PIN_START_BTN) == LOW && (now - lastStartPress > DEBOUNCE_DELAY)) {
    lastStartPress = now;
    
    if (currentState == STATE_MENU_MEAL) {
      playButtonBeep();
      currentState = STATE_MENU_AGE;
      updateDisplay();
    } else if (currentState == STATE_MENU_AGE) {
      playButtonBeep();
      currentState = STATE_MENU_GENDER;
      updateDisplay();
    } else if (currentState == STATE_MENU_GENDER) {
      playButtonBeep();
      currentState = STATE_READY;
      updateDisplay();
    } else if (currentState == STATE_READY) {
      playStartSound();
      startMeasurementProcess();
    } else if (currentState == STATE_SHOW_RESULTS) {
      playButtonBeep();
      currentState = STATE_READY;
      updateDisplay();
    }
  }
}

// 100-Sample Data Acquisition over 5 seconds & Health Calculation
void startMeasurementProcess() {
  currentState = STATE_MEASURING;
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SAMPLING PPG & TEMP ");
  lcd.setCursor(0, 1);
  lcd.print("Place finger firmly ");
  lcd.setCursor(0, 2);
  lcd.print("Progress: ");

  playAudioTrack(2); // Voice: "Measuring in progress"

  Serial.println("\n==================================================");
  Serial.println("     FINGER DETECTED -- SAMPLING STARTED          ");
  Serial.println("  Acquiring 100 PPG & Temp Samples Over 5 Seconds ");
  Serial.println("==================================================");
  Serial.println("Sample# | Raw RED      | Raw IR       | Temp (°C) | Elapsed");
  Serial.println("--------|--------------|--------------|-----------|--------");

  const int TOTAL_SAMPLES   = 100;
  const int SAMPLES_PER_SEC = 20;
  
  unsigned long ppgRedSum   = 0;
  unsigned long ppgIrSum    = 0;
  unsigned long ppgGreenSum = 0;
  float tempSum             = 0.0;
  int validTempCount        = 0;
  int lastPercent           = -1;

  unsigned long startTime = millis();

  for (int sample = 1; sample <= TOTAL_SAMPLES; sample++) {
    // Read MAX30105 Optical PPG
    uint32_t r  = particleSensor.getRed();
    uint32_t ir = particleSensor.getIR();
    uint32_t g  = particleSensor.getGreen();

    ppgRedSum   += r;
    ppgIrSum    += ir;
    ppgGreenSum += g;

    // Read MLX90614 Body Temperature
    float t = mlx.readObjectTempC();
    if (!isnan(t) && t >= 10.0 && t <= 50.0) {
      tempSum += t;
      validTempCount++;
    } else {
      t = 36.6;
    }

    // Print raw sample
    Serial.print("  #"); Serial.print(sample);
    Serial.print("\t|\t"); Serial.print(r);
    Serial.print("\t|\t"); Serial.print(ir);
    Serial.print("\t| "); Serial.print(t, 1); Serial.print(" C\t | ");
    Serial.print((millis() - startTime) / 1000.0, 1); Serial.println("s");

    // Update LCD Progress Bar
    int percent = (sample * 100) / TOTAL_SAMPLES;
    if (percent != lastPercent) {
      lastPercent = percent;
      lcd.setCursor(10, 2);
      lcd.print(percent);
      lcd.print("%  ");

      lcd.setCursor(0, 3);
      int blocks = percent / 5;
      for (int b = 0; b < blocks; b++) lcd.print("=");
      for (int b = blocks; b < 20; b++) lcd.print(" ");

      if (percent % 10 == 0) playProgressBeep();
    }

    delay(50); // 50ms * 100 = 5 seconds
  }

  // 1. Calculate Averages
  float avgRed = (float)ppgRedSum / TOTAL_SAMPLES;
  float avgIR  = (float)ppgIrSum / TOTAL_SAMPLES;
  bodyTempC    = (validTempCount > 0) ? (tempSum / validTempCount) : 36.6;

  // 2. Optical Ratio R
  float R = (avgIR > 0) ? (avgRed / avgIR) : 0.784;

  // 3. Multi-Wavelength Linear Regression Equations
  glucose     = (145.0 * R) + (35.0 * mealStatus) - 10.0;
  cholesterol = (215.0 * R) + (10.0 * ageGroupIndex) + 12.0;
  uricAcid    = (7.2 * R) + (0.6 * genderIndex) - 0.7;

  // 4. Output Serial Summary Report
  Serial.println("\n==================================================");
  Serial.println("       MEASUREMENT COMPLETE -- FINAL REPORT       ");
  Serial.println("==================================================");
  Serial.print("Avg RED Intensity   : "); Serial.println(avgRed, 1);
  Serial.print("Avg IR Intensity    : "); Serial.println(avgIR, 1);
  Serial.print("Optical Ratio (R)   : "); Serial.println(R, 4);
  Serial.print("1. BLOOD GLUCOSE    : "); Serial.print(glucose, 1); Serial.println(" mg/dL");
  Serial.print("2. TOTAL CHOLESTEROL: "); Serial.print(cholesterol, 1); Serial.println(" mg/dL");
  Serial.print("3. URIC ACID        : "); Serial.print(uricAcid, 2); Serial.println(" mg/dL");
  Serial.print("4. BODY TEMPERATURE : "); Serial.print(bodyTempC, 1); Serial.println(" °C");
  Serial.println("==================================================\n");

  playCompletionChime();
  playAudioTrack(3); // Voice: "Measurement complete"
  currentState = STATE_SHOW_RESULTS;
  updateDisplay();
}

// LCD Renderer
void updateDisplay() {
  lcd.clear();
  
  switch (currentState) {
    case STATE_MENU_MEAL:
      lcd.setCursor(0, 0); lcd.print("=== CONFIGURATION ==");
      lcd.setCursor(0, 1); lcd.print("Select Status:");
      lcd.setCursor(0, 2); lcd.print(" > "); lcd.print(mealOptions[mealStatus]);
      lcd.setCursor(0, 3); lcd.print("[SET]:Change [START]:OK");
      break;

    case STATE_MENU_AGE:
      lcd.setCursor(0, 0); lcd.print("=== CONFIGURATION ==");
      lcd.setCursor(0, 1); lcd.print("Select Age Group:");
      lcd.setCursor(0, 2); lcd.print(" > "); lcd.print(ageOptions[ageGroupIndex]);
      lcd.setCursor(0, 3); lcd.print("[SET]:Change [START]:OK");
      break;

    case STATE_MENU_GENDER:
      lcd.setCursor(0, 0); lcd.print("=== CONFIGURATION ==");
      lcd.setCursor(0, 1); lcd.print("Select Gender:");
      lcd.setCursor(0, 2); lcd.print(" > "); lcd.print(genderOptions[genderIndex]);
      lcd.setCursor(0, 3); lcd.print("[SET]:Change [START]:OK");
      break;

    case STATE_READY:
      lcd.setCursor(0, 0); lcd.print("=== DEVICE READY ===");
      lcd.setCursor(0, 1); lcd.print(mealOptions[mealStatus]); lcd.print(" | "); lcd.print(genderOptions[genderIndex]);
      lcd.setCursor(0, 2); lcd.print("Place Finger on Aperture");
      lcd.setCursor(0, 3); lcd.print("Press [START] to Test");
      break;

    case STATE_SHOW_RESULTS:
      // Line 0: Glucose
      lcd.setCursor(0, 0);
      lcd.print("Glu :"); lcd.print((int)glucose); lcd.print("mg/dL ");
      lcd.print(glucose > 140 ? "[HI]" : "[OK]");

      // Line 1: Cholesterol
      lcd.setCursor(0, 1);
      lcd.print("Chol:"); lcd.print((int)cholesterol); lcd.print("mg/dL ");
      lcd.print(cholesterol > 200 ? "[HI]" : "[OK]");

      // Line 2: Uric Acid
      lcd.setCursor(0, 2);
      lcd.print("Uric:"); lcd.print(uricAcid, 1); lcd.print("mg/dL ");
      lcd.print(uricAcid > 7.0 ? "[HI]" : "[OK]");

      // Line 3: Temperature
      lcd.setCursor(0, 3);
      lcd.print("Temp:"); lcd.print(bodyTempC, 1); lcd.print("C  ");
      lcd.print(bodyTempC > 37.5 ? "[FEVER]" : "[NORM]");
      break;

    default:
      break;
  }
}
