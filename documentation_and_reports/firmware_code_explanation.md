# Non-Invasive Health Monitor: ESP8266 Firmware Code Explanation Guide

---

## 1. System Overview & Hardware Architecture

This firmware runs on the **ESP8266 NodeMCU / Wemos D1 Mini** (or **ESP32**) microcontroller. It interfaces simultaneously with two physical sensors on a shared I2C bus:
1. **MAX30105**: High-sensitivity optical PPG sensor (I2C Address: `0x57`).
2. **MLX90614**: Non-contact infrared body temperature sensor (I2C Address: `0x5A`).

### Circuit Pinout Table
| Device | Sensor Pin | ESP8266 NodeMCU Pin | GPIO | Protocol |
|---|---|---|---|---|
| **MAX30105 & MLX90614** | `SDA` | **`D2`** | `GPIO 4` | I2C Data Line (Shared) |
| **MAX30105 & MLX90614** | `SCL` | **`D1`** | `GPIO 5` | I2C Clock Line (Shared) |
| **Power Rails** | `VCC` | `3.3V` | 3.3V | Logic Power |
| **Power Rails** | `GND` | `GND` | GND | Common Ground |

---

## 2. Deep Dive: What is PPG & How Both Sensors Work Completely

---

### A. What is PPG (Photoplethysmography)?

**Photoplethysmography (PPG)** is a non-invasive optical technique used to measure volumetric changes in blood circulation within micro-vascular tissue (such as the fingertip or earlobe).

```
                            THE PPG OPTICAL WAVEFORM
                            
      Light Intensity
            ▲
            │       /│           /│           /│      ▲ AC Component (Heart Beating)
            │      / │          / │          / │      ▼ Pulsatile Blood Volume
            │  ───/──┴─────────/──┴─────────/──┴───
            │  ────────────────────────────────────   ▲ DC Component (Static Tissue,
            │  ────────────────────────────────────   ▼ Bone, Venous Blood Volume)
            └───────────────────────────────────────► Time (Seconds)
```

#### How PPG Works:
1. **Light Emission**: An LED shines light into the skin tissue.
2. **Scattering & Absorption**: As blood pulses through arteriolar capillaries with each heartbeat, blood volume expands and contracts. Blood absorbs specific wavelengths of light.
3. **Photodiode Detection**: A photodetector measures the intensity of light reflected back or transmitted through the tissue.
4. **Signal Components**:
   - **AC Component**: Pulsatile optical signal caused by arterial blood expansion during cardiac contraction (Heartbeats).
   - **DC Component**: Constant baseline optical signal caused by skin tissue, bone, and steady venous blood volume.

---

### B. How the MAX30105 Optical Bio-Sensor Works Completely

The **MAX30105** (manufactured by Maxim Integrated / Analog Devices) is a high-sensitivity optical sensor module designed for pulse oximetry, heart rate monitoring, and non-invasive blood solute analytics.

```
                         MAX30105 INTERNAL SENSOR ARCHITECTURE
                         
                 ┌──────────────────────────────────────────────────┐
                 │                MAX30105 CHIP                     │
                 │                                                  │
                 │  ┌────────────┐  ┌────────────┐  ┌────────────┐  │
                 │  │ RED LED    │  │ IR LED     │  │ GREEN LED  │  │
                 │  │ (660nm)    │  │ (880nm)    │  │ (537nm)    │  │
                 │  └─────┬──────┘  └─────┬──────┘  └─────┬──────┘  │
                 │        │               │               │         │
                 │        └───────────────┼───────────────┘         │
                 │                        ▼                         │
                 │                 FINGERTIP TISSUE                 │
                 │                        │                         │
                 │                        ▼                         │
                 │             ┌──────────────────────┐             │
                 │             │ HIGH-SENSITIVITY     │             │
                 │             │ PHOTODIODE DETECTOR  │             │
                 │             └──────────┬───────────┘             │
                 │                        │                         │
                 │                        ▼                         │
                 │             ┌──────────────────────┐             │
                 │             │ 18-BIT ADC + 32-BYTE │             │
                 │             │ FIFO + AMBIENT CANCEL│             │
                 │             └──────────┬───────────┘             │
                 └────────────────────────┼─────────────────────────┘
                                          │ I2C Bus (0x57)
                                          ▼
                                   [ ESP8266 / ESP32 ]
```

#### 1. Internal Components & Optical Physics:
* **Triple-LED Emitter**:
  * **Red LED ($660\text{nm}$)**: Absorbed heavily by Deoxygenated Hemoglobin ($\text{Hb}$).
  * **Infrared LED ($880\text{nm}$)**: Absorbed heavily by Oxygenated Hemoglobin ($\text{HbO}_2$) and lipids/cholesterol.
  * **Green LED ($537\text{nm}$)**: Absorbed strongly by surface skin capillaries (ideal for heart rate).
* **Photodiode & Ambient Light Cancellation**: Converts reflected photons into electrical current while automatically subtracting surrounding ambient room light interference.
* **18-bit ADC & 32-Sample FIFO Buffer**: Converts analog photodiode current into high-resolution digital integer counts and stores up to 32 readings in FIFO memory.

#### 2. What MAX30105 Outputs:
The MAX30105 outputs **raw digital light reflection counts** over I2C:

$$\text{Example Output: } \text{RED: } 85985 \quad \text{IR: } 109619 \quad \text{GREEN: } 30$$

* **High values ($\sim 80,000 - 120,000$)**: Indicates a finger is placed on the sensor, reflecting light back into the photodiode.
* **Low values ($< 1,000$)**: Indicates free air (no finger covering the sensor).

---

### C. How the MLX90614 IR Temperature Sensor Works Completely

The **MLX90614** (manufactured by Melexis) is a medical-grade, non-contact infrared thermopile thermometer chip.

```
                        MLX90614 INTERNAL SENSOR ARCHITECTURE
                        
                 ┌──────────────────────────────────────────────────┐
                 │                MLX90614 CHIP                     │
                 │                                                  │
                 │  INFRARED RADIATION                              │
                 │  (From Skin Surface)                             │
                 │         │                                        │
                 │         ▼                                        │
                 │  ┌──────────────┐                                │
                 │  │ THERMOPILE   │ (Generates Micro-Volt Signals  │
                 │  │ SENSOR MEMBR.│  via Seebeck / Thermal Effect) │
                 │  └──────┬───────┘                                │
                 │         │                                        │
                 │         ▼                                        │
                 │  ┌──────────────┐                                │
                 │  │ LOW-NOISE    │ 17-bit Signal Amplification    │
                 │  │ AMPLIFIER    │ & Noise Cancellation           │
                 │  └──────┬───────┘                                │
                 │         │                                        │
                 │         ▼                                        │
                 │  ┌──────────────┐                                │
                 │  │ DSP + MATH   │ Converts Radiation to Temp     │
                 │  │ ENGINE (SMBus│ via Stefan-Boltzmann Equation  │
                 │  └──────┬───────┘                                │
                 └─────────┼────────────────────────────────────────┘
                           │ I2C Bus (0x5A)
                           ▼
                    [ ESP8266 / ESP32 ]
```

#### 1. Infrared Physics (Stefan-Boltzmann Law):
All objects above absolute zero ($-273.15\text{ }^\circ\text{C}$) emit infrared energy proportional to their temperature:

$$E = \sigma \cdot \varepsilon \cdot T^4$$

Where:
* $E$ = Emitted Infrared Radiation Energy
* $\sigma$ = Stefan-Boltzmann Constant
* $\varepsilon$ = Skin Surface Emissivity ($\approx 0.98$ for human skin)
* $T$ = Absolute Body Temperature in Kelvin

#### 2. Internal Components:
* **Thermopile Membrane**: Absorbs infrared photons emitted by skin and converts thermal gradient into a tiny micro-volt ($\mu\text{V}$) electrical signal via the Seebeck effect.
* **17-bit ADC & DSP Engine**: Amplifies the micro-volt signal, subtracts internal die ambient temperature ($T_{\text{ambient}}$), applies emissivity calibration factors, and converts radiation into accurate thermal units.
* **Dual-Zone Measurement**: Measures two temperatures simultaneously:
  1. **Ambient Temperature ($T_{\text{ambient}}$)**: Temperature of the surrounding air/sensor housing.
  2. **Object Body Temperature ($T_{\text{object}}$)**: Surface temperature of the target skin/finger.

#### 3. What MLX90614 Outputs:
Unlike raw photodiode counts, the MLX90614 outputs **directly calibrated temperature values** in degrees Celsius ($^\circ\text{C}$) or Fahrenheit ($^\circ\text{F}$) over I2C:

$$\text{Example Output: } \text{Body Temperature: } 36.6\text{ }^\circ\text{C} \quad (97.9\text{ }^\circ\text{F})$$

* Resolution: $0.02\text{ }^\circ\text{C}$
* Medical Accuracy: $\pm 0.2\text{ }^\circ\text{C}$ in the human body range ($36.0\text{ }^\circ\text{C} - 38.0\text{ }^\circ\text{C}$).

---

### D. Summary Comparison Table

| Sensor Feature | MAX30105 Optical PPG | MLX90614 IR Temperature |
|---|---|---|
| **Sensing Principle** | Photoplethysmography (Light Reflection) | Infrared Thermopile (Thermal Radiation) |
| **Emitter** | 3 LEDs (Red 660nm, IR 880nm, Green 537nm) | None (Passive IR Receiver) |
| **Primary Physics** | Beer-Lambert Absorbance Law ($A = \varepsilon c d$) | Stefan-Boltzmann Law ($E = \sigma \varepsilon T^4$) |
| **I2C Address** | **`0x57`** | **`0x5A`** |
| **Raw Sensor Output** | Digital Light Counts (`RED: 85985`, `IR: 109619`) | Calibrated Temperature (`36.6 °C`) |
| **Calculated Health Metric** | Blood Glucose, Cholesterol, Uric Acid | Non-Contact Body Temperature |

---

## 3. Deep Dive: I2C Protocol, SDA, SCL & Shared Bus Communication

### A. What is I2C (Inter-Integrated Circuit)?
**I2C** is a synchronous, multi-device, 2-wire serial communication bus protocol developed by Philips Semiconductor (now NXP). 

Instead of needing separate digital pins for every single sensor, I2C allows **up to 127 different sensors** to share the **exact same 2 wires**!

```
                       SHARED I2C BUS WIRING
                       
                   NodeMCU ESP8266 / ESP32
                   ┌───────────────────────┐
                   │  SDA (D2 / GPIO 4) ───┼─────┬──────────────┬──────────────┐
                   │  SCL (D1 / GPIO 5) ───┼─┬───┼──────────┐   │              │
                   │  3.3V Power Rail   ───┼─┼─┬─┼──────┐   │   │              │
                   │  GND Ground Rail   ───┼─┼─┼─┼──┐   │   │   │              │
                   └───────────────────────┘ │ │ │  │   │   │   │              │
                                             │ │ │  │   │   │   │              │
                    ┌────────────────────────┴─┴─┼──┴───┼───┴┐  │              │
                    │ 4.7kΩ Pull-Up Resistors    │ [R1] │[R2]│  │              │
                    └────────────────────────────┴──┬───┴──┬─┘  │              │
                                                    │      │    │              │
                                 ┌──────────────────┴──────┼────┴───────────┐  │
                                 │ MAX30105 Optical PPG    │                │  │
                                 │ (I2C Address: 0x57)     │                │  │
                                 └─────────────────────────┘                │  │
                                                                            │  │
                                 ┌──────────────────────────────────────────┴──┴┐
                                 │ MLX90614 Temperature Sensor                  │
                                 │ (I2C Address: 0x5A)                          │
                                 └──────────────────────────────────────────────┘
```

---

### B. What are SDA and SCL?

| Signal Line | Full Name | Direction | Function / Role |
|---|---|---|---|
| **SDA** | **Serial Data** | Bidirectional (Half-Duplex) | Carries data bits ($0$s and $1$s), sensor addresses, register requests, and raw measurement readings back and forth between microcontroller and sensors. |
| **SCL** | **Serial Clock** | Output from Master | Pulsed by the microcontroller to synchronize bit-by-bit sampling on the SDA line. Data on SDA is sampled when SCL is **HIGH**. |

#### Why Pull-Up Resistors are Required:
I2C uses **Open-Drain** outputs. Devices can only pull the SDA/SCL lines **LOW to 0V**; they cannot actively drive them HIGH. Two **4.7kΩ pull-up resistors** connected from SDA/SCL to the 3.3V rail continuously pull the lines back up to **HIGH (3.3V)** when no device is pulling them down.

---

### C. How Two (or More) Sensors Work on the EXACT SAME Connections

#### 1. Unique Hardware Addresses
Every I2C device model has a factory-assigned **7-bit binary hardware address**:
* **MAX30105 Address**: `0x57` (`0b1010111`)
* **MLX90614 Address**: `0x5A` (`0b1011010`)
* **LCD PCF8574 Address**: `0x27` (`0b0100111`)

#### 2. Real-World Classroom Analogy 🗣️
Imagine a teacher (the ESP8266 Microcontroller) in a classroom with two students named **"57" (MAX30105)** and **"5A" (MLX90614)**:
1. Teacher calls out loudly: *"Student 57, read me your Red and IR optical values."*
2. Student **5A** hears the message, recognizes it is not their name, and **stays silent**.
3. Student **57** speaks up and answers: *"RED = 85985, IR = 109619"*.
4. Next, teacher calls out: *"Student 5A, read me your infrared body temperature."*
5. Student **57** stays silent, and Student **5A** replies: *"Temperature = 36.6 °C"*.

---

### D. Bit-by-Bit Breakdown: How a 7-Bit Address Travels Across 2 Wires

How do 7 bits of an address travel across just **two wires** (`SDA` and `SCL`)?

#### 1. The 9-Clock-Pulse Transmission Frame
To send a 7-bit address, the microcontroller generates **9 SCL clock pulses**. Each clock pulse transfers exactly **1 bit of information** on the SDA wire:

```
  Total 9 Clock Pulses:
  [Bit 6] [Bit 5] [Bit 4] [Bit 3] [Bit 2] [Bit 1] [Bit 0]  │  [R/W Bit]  │  [ACK Bit]
  └────────────────── 7-Bit Address ───────────────────┘  │  Direction  │  Sensor Reply
```

* **Bits 1 to 7**: The 7-bit binary address of the target sensor.
* **Bit 8 (R/W Bit)**: Direction flag (`0` = Master writing a command, `1` = Master reading data).
* **Bit 9 (ACK Bit)**: Acknowledgment signal (The addressed sensor pulls SDA **LOW** to reply *"I am here!"*).

---

#### 2. Detailed Timing Table for MAX30105 (`0x57` = `0b1010111`)

When the microcontroller wants to write to the MAX30105 sensor (Address `0x57`), it outputs the following voltage states across the 9 SCL pulses:

| Clock Pulse # | Bit Purpose | Binary Value | SDA Line Voltage Level | Action / Explanation |
|:---:|:---:|:---:|:---:|---|
| **START** | Bus Alert | — | **HIGH $\rightarrow$ LOW** while SCL is HIGH | Signals all sensors to wake up and listen. |
| **Pulse 1** | Address Bit 6 (MSB) | **`1`** | **HIGH (3.3V)** | Transmits 1st address bit. |
| **Pulse 2** | Address Bit 5 | **`0`** | **LOW (0V)** | Transmits 2nd address bit. |
| **Pulse 3** | Address Bit 4 | **`1`** | **HIGH (3.3V)** | Transmits 3rd address bit. |
| **Pulse 4** | Address Bit 3 | **`0`** | **LOW (0V)** | Transmits 4th address bit. |
| **Pulse 5** | Address Bit 2 | **`1`** | **HIGH (3.3V)** | Transmits 5th address bit. |
| **Pulse 6** | Address Bit 1 | **`1`** | **HIGH (3.3V)** | Transmits 6th address bit. |
| **Pulse 7** | Address Bit 0 (LSB) | **`1`** | **HIGH (3.3V)** | Transmits 7th address bit. |
| **Pulse 8** | Read / Write (R/W) | **`0`** | **LOW (0V)** | `0` = Write command to MAX30105. |
| **Pulse 9** | Acknowledge (ACK) | **`0`** | **LOW (0V)** (Pulled by MAX30105) | **MAX30105 pulls SDA LOW** to confirm receipt! MLX90614 stays silent. |

---

#### 3. Visual Waveform Diagram

Here is what an oscilloscope sees on the `SDA` and `SCL` wires during the address transfer:

```
  SCL (Clock Pin D1)
        1     2     3     4     5     6     7     8     9 (ACK)
       ┌─┐   ┌─┐   ┌─┐   ┌─┐   ┌─┐   ┌─┐   ┌─┐   ┌─┐   ┌─┐
  ───┐ │ │   │ │   │ │   │ │   │ │   │ │   │ │   │ │   │ │   ┌───
     └───┘   └───┘   └───┘   └───┘   └───┘   └───┘   └───┘   └───┘   └───

  SDA (Data Pin D2) - Transmitting 0x57 (1010111)
      ┌─────┐     ┌─────┐     ┌─────────────────┐       ┌────────
  ──┐ │ '1' │     │ '1' │     │ '1'   '1'   '1' │ '0'   │ MAX30105 ACK
    └───┘   └─────┘     └─────┘                 └───────┘ (Pulls 0V)
      Bit 6  Bit 5 Bit 4 Bit 3  Bit 2 Bit 1 Bit 0  R/W
```

1. **SCL Clock Synchronization**: The microcontroller toggles SCL HIGH then LOW for each of the 9 pulses.
2. **SDA Sampling**: Data on SDA is only read when SCL is **HIGH**.
3. **Selective Addressing**: 
   - **MAX30105** compares `1-0-1-0-1-1-1` with its internal hardwired ROM `0x57` $\rightarrow$ **MATCH!** It pulls Pulse 9 LOW to ACK.
   - **MLX90614** compares `1-0-1-0-1-1-1` with its internal hardwired ROM `0x5A` (`1-0-1-1-0-1-0`) $\rightarrow$ **NO MATCH!** It ignores the rest of the message.

---

## 4. Block-by-Block Code Breakdown

---

### Block 1: Library Includes & Global Sensor Objects
```cpp
#include <Wire.h>
#include "MAX30105.h"
#include <Adafruit_MLX90614.h>

MAX30105 particleSensor;
Adafruit_MLX90614 mlx = Adafruit_MLX90614();
```
* **`Wire.h`**: Standard Arduino library managing the two-wire I2C protocol.
* **`MAX30105.h`**: SparkFun library providing drivers to read Red ($660\text{nm}$), Infra-Red ($880\text{nm}$), and Green ($537\text{nm}$) photodiode intensities.
* **`Adafruit_MLX90614.h`**: Drivers for non-contact infrared thermal measurements.
* **`particleSensor` & `mlx`**: Global objects used to communicate with both sensors.

---

### Block 2: Patient Profile Variables & Lookups
```cpp
int mealStatus = 0; // 0: Fasting, 1: Post-Meal
int ageGroup   = 1; // 0: 18-35 yrs, 1: 36-55 yrs, 2: 56+ yrs
int gender     = 1; // 1: Male, 0: Female

const char* mealStr[]   = {"Fasting", "Post-Meal"};
const char* ageStr[]    = {"18-35 yrs", "36-55 yrs", "56+ yrs"};
const char* genderStr[] = {"Female", "Male"};
```
* **Patient Profile Settings**: Stores patient metadata to adjust linear regression baseline offsets:
  * `mealStatus`: Toggles between Fasting baseline and Post-Meal glucose offset (+35 mg/dL).
  * `ageGroup`: Toggles age brackets for cholesterol baseline adjustments (+10 mg/dL per bracket).
  * `gender`: Toggles renal clearance offset for Uric Acid (+0.6 mg/dL for males).

---

### Block 3: Hardware Initialization (`setup()`)
```cpp
void setup() {
  Serial.begin(115200);
  Wire.begin(D2, D1);
  Wire.setClock(100000); // 100kHz I2C Bus

  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) { ... }
  
  byte ledBrightness = 0x1F; // ~6.4mA LED current
  byte sampleAverage = 4;    // Average 4 internal samples per reading
  byte ledMode       = 3;    // Multi-LED mode (Red + IR + Green)
  int sampleRate     = 100;  // 100Hz sampling rate
  int pulseWidth     = 411;  // 411 microseconds LED pulse duration
  int adcRange       = 4096; // 16-bit ADC resolution range

  particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);

  if (!mlx.begin()) { ... }
}
```
* **`Wire.begin(D2, D1)`**: Initializes ESP8266 I2C pins (`D2` = SDA, `D1` = SCL).
* **`Wire.setClock(100000)`**: Sets bus speed to 100 kHz for universal compatibility with MLX90614.
* **`particleSensor.begin(Wire, ...)`**: Checks if MAX30105 is connected at address `0x57`.
* **`particleSensor.setup(...)`**: Configures internal LED drivers, ADC resolution, and optical pulse width.
* **`mlx.begin()`**: Checks if MLX90614 IR sensor is connected at address `0x5A`.

---

### Block 4: Finger Presence Trigger (`loop()`)
```cpp
void loop() {
  long redValue = particleSensor.getRed();
  long irValue  = particleSensor.getIR();

  if (redValue > 20000 && irValue > 20000) {
    run5SecondMeasurement();
  } else {
    Serial.println(">>> WAITING FOR FINGER... Place finger on optical sensor.");
    delay(1000);
  }
}
```
* **Threshold Detection**: In free air, `redValue` and `irValue` are very small ($< 1,000$). When a finger covers the optical sensor, light reflects back, boosting readings above $20,000$.
* **Automatic Launch**: As soon as `redValue > 20000`, the device automatically triggers the 5-second sampling routine.

---

### Block 5: 5-Second (100 Samples) Data Acquisition (`run5SecondMeasurement()`)
```cpp
const int TOTAL_SAMPLES   = 100; // 100 samples * 50ms = 5 seconds
const int SAMPLES_PER_SEC = 20;

for (int sample = 1; sample <= TOTAL_SAMPLES; sample++) {
  uint32_t r  = particleSensor.getRed();
  uint32_t ir = particleSensor.getIR();
  uint32_t g  = particleSensor.getGreen();

  ppgRedSum   += r;
  ppgIrSum    += ir;
  ppgGreenSum += g;

  if (sample % SAMPLES_PER_SEC == 0) {
    float runningR = (float)ppgRedSum / ppgIrSum;
    // Prints running average every 1 second
  }

  delay(50); // 50ms per sample
}
```
* **100 Samples over 5 Seconds**: Samples light intensity every $50\text{ms}$ ($20\text{ Hz}$ rate).
* **Noise Filtering**: Accumulates sums (`ppgRedSum`, `ppgIrSum`) across 100 points to average out ambient light ripples and small finger tremors.
* **Live Telemetry**: Prints sample count and 1-second running average progress tables to the Serial Monitor.

---

### Block 6: Optical Ratio ($R$) & Linear Regression Computation
```cpp
float avgRed = (float)ppgRedSum / TOTAL_SAMPLES;
float avgIR  = (float)ppgIrSum / TOTAL_SAMPLES;

// Compute Optical Absorbance Ratio R = RED / IR
float R = avgRed / avgIR;

// Linear Regression Equations (CENIM 2022 / IC2IE 2022)
float glucose     = (145.0 * R) + (35.0 * mealStatus) - 10.0;
float cholesterol = (215.0 * R) + (10.0 * ageGroup) + 12.0;
float uricAcid    = (7.2 * R) + (0.6 * gender) - 0.7;
```
1. **Mean Intensities**: Computes `avgRed` and `avgIR`.
2. **Optical Ratio $R$**: Calculates $R = \frac{\text{avgRed}}{\text{avgIR}}$ (typically $0.75 - 0.85$ for human tissue).
3. **Linear Regression Models**:
   * **Glucose**: Maps ratio $R$ to blood sugar range ($70-160\text{ mg/dL}$) plus meal offset.
   * **Cholesterol**: Maps ratio $R$ to total cholesterol range ($150-240\text{ mg/dL}$) plus age bracket offset.
   * **Uric Acid**: Maps ratio $R$ to uric acid range ($3.5-7.5\text{ mg/dL}$) plus gender offset.

---

### Block 7: Infrared Temperature Reading & Final Report Output
```cpp
float bodyTempC = mlx.readObjectTempC();

// Diagnostic Status Evaluations
if (mealStatus == 0) {
  Serial.println(glucose > 126 ? "[HIGH / DIABETIC]" : (glucose > 100 ? "[PREDIABETIC]" : "[NORMAL FASTING]"));
}

if (bodyTempC > 37.5) {
  Serial.println("[FEVER DETECTED]");
} else {
  Serial.println("[NORMAL BODY TEMP]");
}
```
* **Non-Contact IR Thermal Reading**: `mlx.readObjectTempC()` retrieves skin/body surface temperature directly via I2C.
* **Diagnostic Evaluation**: Compares calculated values against clinical guidelines and prints a structured summary.

---

## 5. Executive Flowchart of the Firmware

```
[ Power ON / Reset ]
         │
         ▼
[ setup(): Init I2C (100kHz), MAX30105 (0x57) & MLX90614 (0x5A) ]
         │
         ▼
[ loop(): Poll MAX30105 Red & IR light levels ]
         │
         ├── (Red & IR < 20,000) ──► Wait 1 second ──► [ Loop Back ]
         │
         └── (Red & IR > 20,000) ──► Finger Detected!
                                           │
                                           ▼
                    [ Sample 100 optical data points over 5 seconds ]
                                           │
                                           ▼
                    [ Compute averages & Optical Ratio R = avgRED / avgIR ]
                                           │
                                           ▼
                    [ Calculate Linear Regression: Glucose, Chol, Uric Acid ]
                                           │
                                           ▼
                    [ Read MLX90614 Non-Contact Body Temperature ]
                                           │
                                           ▼
                    [ Output Final Report + Clinical Tags to Serial Monitor ]
```
