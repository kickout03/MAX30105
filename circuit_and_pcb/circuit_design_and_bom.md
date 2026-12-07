# Non-Invasive Lipid & Health Monitoring System: Circuit Design & Complete Bill of Materials (BOM)

Based on thorough analysis of the two research papers:
1. *Non-Invasive Detection System for Blood Sugar, Cholesterol, Uric Acid, and Body Temperature Using MAX30105 and MLX90614 Sensors* (CENIM 2022)
2. *Non-Invasive IoT Home Medical Check-up Programming to Monitor Blood Sugar, Cholesterol, Uric Acid, and Body Temperature* (IC2IE 2022)

---

## 1. Complete Bill of Materials (BOM)

### A. Core Processing & Control
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **Primary Microcontroller** | ESP32 WEMOS LOLIN 32 Lite | 1 | 32-bit Dual-Core 240MHz, 4MB Flash, Integrated Wi-Fi & Bluetooth, onboard LiPo charger | **Mandatory** |
| **Secondary Microcontroller** | ESP32 WEMOS LOLIN 32 Lite / ESP32-WROOM-32 | 1 | Dedicated coprocessor for simultaneous high-rate PPG/BPM calculations to prevent I2C bus collision | **Optional (Recommended Upgrade)** |

---

### B. Optical & Thermal Sensors
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **Optical Bio-Sensor** | MAX30105 Breakout Board | 1 | Triple-LED (Red 660nm, IR 880nm, Green 537nm) photoplethysmography sensor for glucose, cholesterol, and uric acid estimation | **Mandatory** |
| **Infrared Temperature Sensor** | MLX90614 (MLX90614ESF-BCC or DAA) | 1 | Non-contact medical-grade IR thermopile sensor (17-bit ADC) for body temperature | **Mandatory** |
| **Sensor Finger Guide / Enclosure Slot** | Custom 3D Printed / Molded Aperture | 1 | Prevents ambient light interference on MAX30105 and maintains fixed 0.5mm distance for MLX90614 | **Mandatory** |

---

### C. Display & Audio Interface
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **LCD Display** | 20x4 Character LCD (Blue/Yellow-Green Backlight) | 1 | Displays 4 parameters simultaneously (Glucose, Cholesterol, Uric Acid, Temp) + menu navigation | **Mandatory** |
| **I2C LCD Backpack** | PCF8574 I2C Module for 1602/2004 LCD | 1 | Converts 16-pin LCD parallel bus into 2-wire I2C interface (SDA/SCL) | **Mandatory** |
| **Audio Synthesizer / Player** | DFPlayer Mini (FN-M16P MP3 module) | 1 | Hardware MP3/WAV voice prompt player for audio readouts and user guidance | **Mandatory** |
| **Audio Storage** | MicroSD Card (8GB / 16GB Class 10 FAT32) | 1 | Stores pre-recorded voice audio prompt tracks (`/01/001.mp3`, etc.) | **Mandatory** |
| **Speaker** | 8Ω 0.5W - 3W Speaker (40mm diameter) | 1 | Emits voice output prompts and measurement completion alerts | **Mandatory** |
| **Audio DAC / Amp Module** | PAM8403 2x3W Class-D Audio Amplifier | 1 | Boosts voice feedback volume for loud environments | **Optional** |

---

### D. Power Supply & Management
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **Rechargeable Battery Pack** | 7.4V Li-ion Pack (2S 18650 cells, ~2200-3000mAh) | 1 | Primary portable power source | **Mandatory (for 7.4V design)** |
| **Single-Cell Battery Option** | 3.7V LiPo Battery (1S ~2000mAh with JST PH 2.0 connector) | 1 | Direct plug into WEMOS Lolin 32 Lite JST battery port | **Optional Alternative** |
| **DC-DC Step-Down Converter** | LM2596 Buck Converter or MP1584EN Module | 1 | Steps down 7.4V battery voltage to regulated 5.0V system rail | **Mandatory (if using 7.4V)** |
| **2S Li-ion BMS Protection Board** | 2S 8A 7.4V Li-ion PCM/BMS Board | 1 | Protects battery pack against overcharge, overdischarge, overcurrent | **Mandatory (for 7.4V battery)** |
| **Power Switch** | SPST / DPDT Rocker Switch | 1 | Main ON/OFF power control switch | **Mandatory** |
| **Charging Port / Module** | 2S Li-ion Balance Charger Port / Type-C Charging Board | 1 | Safe recharging interface for the battery pack | **Mandatory** |
| **Battery Level Indicator** | 2S Battery Level Indicator Module / Voltage Divider Circuit | 1 | Visual LED bar or ADC reading of battery percentage | **Optional** |

---

### E. User Input & Tactile Controls
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **Push Buttons** | 6x6mm Tactile Momentary Push Buttons | 2 | **START Button**: Confirm selection & start test<br>**SET Button**: Cycle options (Fasting, Post-meal, Age, Gender) | **Mandatory** |
| **Reset Button** | Tactile Switch | 1 | System hard-reset switch connected to ESP32 EN/RST pin | **Optional** |

---

### F. Passive Components, Signal Protection & Interconnects
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **UART Damping Resistor** | 1kΩ 1/4W Resistor | 1 | Placed in series on ESP32 TX -> DFPlayer RX line to eliminate audio noise & voltage offset | **Mandatory** |
| **I2C Pull-Up Resistors** | 4.7kΩ 1/4W Resistors | 2 | Pull-ups on SDA (GPIO19) and SCL (GPIO23) lines to 3.3V rail | **Mandatory (if breakout boards lack onboard pullups)** |
| **Button Pull-Down / Pull-Up Resistors** | 10kΩ 1/4W Resistors | 2 | Ensures stable logic levels for SET and START buttons | **Mandatory (if using external pullup/pulldown)** |
| **Power Filtering Capacitors** | 100µF 16V Electrolytic Capacitors | 2 | Placed across 5V rail and 3.3V rail to smooth current spikes from MAX30105 LEDs | **Mandatory** |
| **Decoupling Capacitors** | 0.1µF (100nF) Ceramic Capacitors | 4 | Noise decoupling near sensor power pins | **Mandatory** |
| **Logic Level Converter** | 4-Channel I2C Bi-directional Logic Level Shifter (3.3V to 5V) | 1 | Safely steps up 3.3V I2C logic to 5V for LCD I2C backpack | **Optional (Highly Recommended)** |

---

### G. Prototyping, Wiring & Enclosure Hardware
| Component | Specification / Model | Qty | Purpose / Role | Mandatory / Optional |
|---|---|---|---|---|
| **PCB / Prototype Board** | Double-sided Perfboard / Custom Designed PCB | 1 | Circuit assembly and component mounting | **Mandatory** |
| **Microcontroller Headers** | Female & Male Pin Header Connectors (2.54mm pitch) | 1 set | Modular socketing of ESP32, DFPlayer, and sensors | **Mandatory** |
| **Connecting Wires** | 24 AWG Silicone Wire & Jumper Wires | 1 set | Circuit interconnections | **Mandatory** |
| **Enclosure Case** | 3D Printed ABS/PLA custom housing with finger aperture | 1 | Handheld portable housing for health checkup device | **Mandatory** |
| **Heat Shrink Tubing / Standoffs** | M3 Nylon Standoffs & Screws | 1 set | Board mounting and insulation | **Mandatory** |

---

## 2. Complete Circuit Pinout & Wiring Matrix

### Microcontroller: ESP32 WEMOS LOLIN 32 Lite

| Pin Name | Connected Device | Function / Signal | Notes |
|---|---|---|---|
| **3V3** | MLX90614 (VCC), MAX30105 (3V3), Pull-ups | 3.3V System Logic Power Rail | From Lolin 32 Lite LDO |
| **GND** | Common Ground Rail | Common System Ground | Connect ALL grounds together |
| **5V / VIN** | Output of DC Buck Converter (5V) | System Power Input | Powers MCU, LCD 20x4, DFPlayer |
| **GPIO 19** | MAX30105 (SDA), MLX90614 (SDA), LCD I2C (SDA) | Shared I2C Data Line | Requires 4.7kΩ pull-up to 3.3V |
| **GPIO 23** | MAX30105 (SCL), MLX90614 (SCL), LCD I2C (SCL) | Shared I2C Clock Line | Requires 4.7kΩ pull-up to 3.3V |
| **GPIO 17** | DFPlayer Mini Pin 2 (RX) | UART TX (ESP32 -> DFPlayer) | **Must include 1kΩ series resistor** |
| **GPIO 16** | DFPlayer Mini Pin 3 (TX) | UART RX (DFPlayer -> ESP32) | Direct connection |
| **GPIO 14** | SET Push Button | Digital Input (Option Select) | Pulled UP internally/externally |
| **GPIO 27** | START / CHECK Push Button | Digital Input (Confirm/Start) | Pulled UP internally/externally |

---

## 3. Key Circuit Design Guidelines & Gotchas

1. **Shared I2C Bus Management**:
   - MAX30105 default I2C address: `0x57`
   - MLX90614 default I2C address: `0x5A`
   - LCD PCF8574 default I2C address: `0x27` or `0x3F`
   - *Timing Rule*: Do NOT sample MAX30105 high-frequency PPG stream and MLX90614 temperature simultaneously on the same I2C bus cycle. Read 300 IR data points from MAX30105 first (~15 seconds), finish regression computation, then read MLX90614.

2. **Power Filtering for MAX30105**:
   - The MAX30105 internal LEDs draw pulsed current. A 100µF electrolytic capacitor + 0.1µF ceramic capacitor across the MAX30105 VCC and GND pins prevents ripple noise from affecting ADC precision.

3. **Audio Noise Suppression**:
   - DFPlayer Mini can introduce power supply hum into the speaker if power is dirty. Connecting DFPlayer power directly after the step-down buck converter and adding a 1kΩ resistor on its RX line resolves this.
