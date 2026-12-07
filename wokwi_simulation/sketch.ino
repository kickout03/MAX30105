/*
 * Non-Invasive Lipid & Health Monitoring System
 * Firmware Simulation Sketch for Wokwi / ESP32 Hardware
 * 
 * Hardware Pin Mapping:
 * - I2C SDA: GPIO 19
 * - I2C SCL: GPIO 23
 * - LCD 20x4 PCF8574: Address 0x27
 * - SET Button: GPIO 14 (Internal Pull-up)
 * - START Button: GPIO 27 (Internal Pull-up)
 * - Audio Speaker / Buzzer: GPIO 25
 * - DFPlayer TX/RX: HardwareSerial2 (TX: GPIO 17, RX: GPIO 16)
 * - Simulated Analog PPG: GPIO 34
 * - Simulated Analog Temp: GPIO 35
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <HardwareSerial.h>

// Initialize 20x4 LCD (Address 0x27)
LiquidCrystal_I2C lcd(0x27, 20, 4);

// DFPlayer Hardware Serial 2
HardwareSerial dfPlayerSerial(2); // UART2: TX=17, RX=16

// Pin Definitions
#define PIN_SET_BTN    14
#define PIN_START_BTN  27
#define PIN_SPEAKER    25
#define PIN_PPG_SIM    34
#define PIN_TEMP_SIM   35
#define I2C_SDA        19
#define I2C_SCL        23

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
int mealTypeIndex = 0; // 0: Fasting, 1: Post-Meal
const char* mealOptions[] = {"Fasting", "Post-Meal"};

int ageGroupIndex = 1; // 0: 18-35, 1: 36-55, 2: 56+
const char* ageOptions[] = {"18-35 yrs", "36-55 yrs", "56+ yrs"};

int genderIndex = 0; // 0: Male, 1: Female
const char* genderOptions[] = {"Male", "Female"};

// Measured Health Variables
float glucose = 0.0;     // mg/dL
float cholesterol = 0.0; // mg/dL
float uricAcid = 0.0;    // mg/dL
float bodyTemp = 0.0;    // °C

// Button Debounce Timers
unsigned long lastSetPress = 0;
unsigned long lastStartPress = 0;
const unsigned long DEBOUNCE_DELAY = 250;

// ----------------------------------------------------
// Speaker Sound / Tone Generators for Wokwi
// ----------------------------------------------------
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
  int notes[] = {523, 659, 784, 1047}; // C5, E5, G5, C6
  for (int i = 0; i < 4; i++) {
    tone(PIN_SPEAKER, notes[i], 120);
    delay(130);
  }
  noTone(PIN_SPEAKER);
}

// DFPlayer Command Helper
void playAudioTrack(uint16_t trackNumber) {
  byte playCmd[10] = {0x7E, 0xFF, 0x06, 0x03, 0x00, (byte)(trackNumber >> 8), (byte)(trackNumber & 0xFF), 0x00, 0x00, 0xEF};
  uint16_t sum = 0;
  for (int i = 1; i < 7; i++) sum += playCmd[i];
  uint16_t checksum = 0xFFFF - sum + 1;
  playCmd[7] = (byte)(checksum >> 8);
  playCmd[8] = (byte)(checksum & 0xFF);

  dfPlayerSerial.write(playCmd, 10);
  Serial.print("[DFPlayer] Playing Voice Track #");
  Serial.println(trackNumber);
}

void setup() {
  Serial.begin(115200);
  Serial.println("--- Starting Non-Invasive Health Monitor ---");

  // Initialize I2C Bus on GPIO 19 (SDA) and GPIO 23 (SCL)
  Wire.begin(I2C_SDA, I2C_SCL);

  // Initialize DFPlayer UART (TX: 17, RX: 16)
  dfPlayerSerial.begin(9600, SERIAL_8N1, 16, 17);

  // Configure Pins
  pinMode(PIN_SET_BTN, INPUT_PULLUP);
  pinMode(PIN_START_BTN, INPUT_PULLUP);
  pinMode(PIN_SPEAKER, OUTPUT);
  pinMode(PIN_PPG_SIM, INPUT);
  pinMode(PIN_TEMP_SIM, INPUT);

  // Initialize LCD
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

  playStartSound();   // Startup audio chime
  playAudioTrack(1);  // Welcome audio prompt over UART
  delay(1500);

  updateDisplay();
}

void loop() {
  handleButtons();
}

// ----------------------------------------------------
// Button Input Handling & Navigation
// ----------------------------------------------------
void handleButtons() {
  unsigned long now = millis();

  // SET Button Handler (Cycle Options)
  if (digitalRead(PIN_SET_BTN) == LOW && (now - lastSetPress > DEBOUNCE_DELAY)) {
    lastSetPress = now;
    playButtonBeep();
    
    if (currentState == STATE_MENU_MEAL) {
      mealTypeIndex = (mealTypeIndex + 1) % 2;
    } else if (currentState == STATE_MENU_AGE) {
      ageGroupIndex = (ageGroupIndex + 1) % 3;
    } else if (currentState == STATE_MENU_GENDER) {
      genderIndex = (genderIndex + 1) % 2;
    } else if (currentState == STATE_SHOW_RESULTS) {
      currentState = STATE_MENU_MEAL; // Reset test loop
    }
    updateDisplay();
  }

  // START Button Handler (Confirm / Proceed / Test)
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
      playStartSound(); // Play test launch fanfare sound!
      startMeasurementProcess();
    } else if (currentState == STATE_SHOW_RESULTS) {
      playButtonBeep();
      currentState = STATE_READY; // Retest with same profile
      updateDisplay();
    }
  }
}

// ----------------------------------------------------
// Measurement & Regression Simulation Logic
// ----------------------------------------------------
void startMeasurementProcess() {
  currentState = STATE_MEASURING;
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SAMPLING PPG & TEMP ");
  lcd.setCursor(0, 1);
  lcd.print("Place finger firmly ");
  lcd.setCursor(0, 2);
  lcd.print("Progress: ");

  playAudioTrack(2); // DFPlayer: "Measuring in progress, hold steady"

  // 300-Sample Data Acquisition over 15 seconds (50ms per sample)
  long ppgSum = 0;
  long tempSum = 0;
  const int TOTAL_SAMPLES = 300;
  const int SAMPLES_PER_SEC = 20; // 20 samples * 50ms = 1 second
  int lastPercent = -1;

  Serial.println();
  Serial.println("==================================================");
  Serial.println("     LIVE SENSOR DATA ACQUISITION STARTED         ");
  Serial.println("  300 Samples | 15 Seconds | 50ms Interval        ");
  Serial.println("==================================================");
  Serial.println();
  Serial.println("Sample# | Raw PPG (ADC) | Raw Temp (ADC) | Elapsed");
  Serial.println("--------|---------------|----------------|--------");

  unsigned long startTime = millis();

  for (int sample = 1; sample <= TOTAL_SAMPLES; sample++) {
    // Read raw ADC inputs continuously
    int rawPPG = analogRead(PIN_PPG_SIM);
    int rawTemp = analogRead(PIN_TEMP_SIM);
    ppgSum += rawPPG;
    tempSum += rawTemp;

    // Print every live reading to Serial Monitor
    Serial.print("  #");
    Serial.print(sample);
    Serial.print("\t|\t");
    Serial.print(rawPPG);
    Serial.print("\t|\t");
    Serial.print(rawTemp);
    Serial.print("\t | ");
    Serial.print((millis() - startTime) / 1000.0, 1);
    Serial.println("s");

    // Print running average summary every 1 second (every 20 samples)
    if (sample % SAMPLES_PER_SEC == 0) {
      int elapsedSec = sample / SAMPLES_PER_SEC;
      float runningAvgPPG = (float)ppgSum / sample;
      float runningAvgTemp = (float)tempSum / sample;

      Serial.println("  --------------------------------------------------");
      Serial.print("  SECOND ");
      Serial.print(elapsedSec);
      Serial.print("/15 | Samples: ");
      Serial.print(sample);
      Serial.println("/300");
      Serial.print("  Running Avg PPG:  ");
      Serial.print(runningAvgPPG, 1);
      Serial.print("  -> Glucose Est: ");
      Serial.print(map((long)runningAvgPPG, 0, 4095, 75, 175));
      Serial.println(" mg/dL");
      Serial.print("  Running Avg Temp: ");
      Serial.print(runningAvgTemp, 1);
      Serial.print("  -> Body Temp Est: ");
      Serial.print(map((long)runningAvgTemp, 0, 4095, 360, 385) / 10.0, 1);
      Serial.println(" C");
      Serial.println("  --------------------------------------------------");
    }

    int percent = (sample * 100) / TOTAL_SAMPLES;

    // Update display UI only when percentage changes to avoid LCD flicker
    if (percent != lastPercent) {
      lastPercent = percent;

      lcd.setCursor(10, 2);
      lcd.print(percent);
      lcd.print("%  ");

      // Draw progress bar line (20 blocks total)
      lcd.setCursor(0, 3);
      int blocks = percent / 5;
      for (int b = 0; b < blocks; b++) lcd.print("=");
      for (int b = blocks; b < 20; b++) lcd.print(" ");

      // Sound progress click every 10% interval
      if (percent % 10 == 0) {
        playProgressBeep();
      }
    }

    delay(50); // 300 samples * 50ms = 15,000ms (15 seconds)
  }

  // Compute 15-second multi-sample averages
  float avgPPG = (float)ppgSum / TOTAL_SAMPLES;
  float avgTemp = (float)tempSum / TOTAL_SAMPLES;

  // Print final summary to Serial Monitor
  Serial.println();
  Serial.println("==================================================");
  Serial.println("        SAMPLING COMPLETE -- FINAL RESULTS       ");
  Serial.println("==================================================");
  Serial.print("Total Samples: ");
  Serial.print(TOTAL_SAMPLES);
  Serial.print("  | Duration: ");
  Serial.print((millis() - startTime) / 1000.0, 1);
  Serial.println("s");
  Serial.print("Final Avg PPG ADC:  ");
  Serial.println(avgPPG, 2);
  Serial.print("Final Avg Temp ADC: ");
  Serial.println(avgTemp, 2);
  Serial.println("==================================================");

  // Map 15-second averaged sensor inputs to non-invasive regression equations
  glucose = map((long)avgPPG, 0, 4095, 75, 175) + random(-3, 3);
  cholesterol = map((long)avgPPG, 0, 4095, 150, 230) + random(-5, 5);
  uricAcid = (map((long)avgPPG, 0, 4095, 38, 78) / 10.0);
  bodyTemp = (map((long)avgTemp, 0, 4095, 360, 385) / 10.0);

  playCompletionChime(); // Triumphant sound on test end!
  playAudioTrack(3);     // DFPlayer: "Measurement complete"
  currentState = STATE_SHOW_RESULTS;
  updateDisplay();
}

// ----------------------------------------------------
// LCD UI Render Function
// ----------------------------------------------------
void updateDisplay() {
  lcd.clear();
  
  switch (currentState) {
    case STATE_MENU_MEAL:
      lcd.setCursor(0, 0);
      lcd.print("=== CONFIGURATION ==");
      lcd.setCursor(0, 1);
      lcd.print("Select Status:");
      lcd.setCursor(0, 2);
      lcd.print(" > ");
      lcd.print(mealOptions[mealTypeIndex]);
      lcd.setCursor(0, 3);
      lcd.print("[SET]:Change [START]:OK");
      break;

    case STATE_MENU_AGE:
      lcd.setCursor(0, 0);
      lcd.print("=== CONFIGURATION ==");
      lcd.setCursor(0, 1);
      lcd.print("Select Age Group:");
      lcd.setCursor(0, 2);
      lcd.print(" > ");
      lcd.print(ageOptions[ageGroupIndex]);
      lcd.setCursor(0, 3);
      lcd.print("[SET]:Change [START]:OK");
      break;

    case STATE_MENU_GENDER:
      lcd.setCursor(0, 0);
      lcd.print("=== CONFIGURATION ==");
      lcd.setCursor(0, 1);
      lcd.print("Select Gender:");
      lcd.setCursor(0, 2);
      lcd.print(" > ");
      lcd.print(genderOptions[genderIndex]);
      lcd.setCursor(0, 3);
      lcd.print("[SET]:Change [START]:OK");
      break;

    case STATE_READY:
      lcd.setCursor(0, 0);
      lcd.print("=== DEVICE READY ===");
      lcd.setCursor(0, 1);
      lcd.print(mealOptions[mealTypeIndex]);
      lcd.print(" | ");
      lcd.print(genderOptions[genderIndex]);
      lcd.setCursor(0, 2);
      lcd.print("Place Finger on Aperture");
      lcd.setCursor(0, 3);
      lcd.print("Press [START] to Test");
      break;

    case STATE_SHOW_RESULTS:
      // Line 0: Glucose
      lcd.setCursor(0, 0);
      lcd.print("Glu :");
      lcd.print((int)glucose);
      lcd.print("mg/dL ");
      lcd.print(glucose > 140 ? "[HI]" : "[OK]");

      // Line 1: Cholesterol
      lcd.setCursor(0, 1);
      lcd.print("Chol:");
      lcd.print((int)cholesterol);
      lcd.print("mg/dL ");
      lcd.print(cholesterol > 200 ? "[HI]" : "[OK]");

      // Line 2: Uric Acid
      lcd.setCursor(0, 2);
      lcd.print("Uric:");
      lcd.print(uricAcid, 1);
      lcd.print("mg/dL ");
      lcd.print(uricAcid > 7.0 ? "[HI]" : "[OK]");

      // Line 3: Temperature
      lcd.setCursor(0, 3);
      lcd.print("Temp:");
      lcd.print(bodyTemp, 1);
      lcd.print("C  ");
      lcd.print(bodyTemp > 37.5 ? "[FEVER]" : "[NORM]");
      break;

    default:
      break;
  }
}
