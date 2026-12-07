# Non-Invasive Lipid & Health Monitoring System
**7th Semester B.Tech Capstone Project (Electronics & Communication Engineering)**  
*Project Team: Dhruv Goyal &bull; Rishabh Saxena &bull; Aaditya*

---

## 📁 Repository Directory Structure

```
├── firmware/                              # Microcontroller C++ Source Code (.ino)
│   ├── lolin32_serial_health_monitor/     # Main Production Firmware (ESP32 / WEMOS LOLIN D32)
│   ├── esp32_hardware_health_monitor/     # DevKit V1 Firmware with I2C 20x4 LCD & DFPlayer
│   └── esp8266_max30105_health_monitor/   # NodeMCU / ESP8266 Version
│
├── circuit_and_pcb/                       # Electrical Schematics, PCB & BOM
│   ├── final_circuit_diagram.html         # Interactive White-Theme Vector Schematic (Printable / SVG)
│   ├── final_circuit_design_and_schematic.md # Master Pinout Matrix & Schematic Documentation
│   ├── circuit diagram.pdf                # Exported Print-Ready PDF Schematic
│   ├── lipid-monitor-perfboard.html       # Hole-by-Hole Interactive Perfboard Assembly Guide
│   ├── bom_and_circuit_diagram.html       # Complete Bill of Materials (BOM) with Purchase Links
│   └── circuit_design_and_bom.md          # Technical BOM & Hardware Specifications
│
├── mechanical_and_enclosure/              # 3D CAD Enclosure, Optical Cradle & Sensor Physics
│   ├── cradle_3d_viewer.html              # Interactive 3D WebGL Finger Casing Viewer (Photos & CAD Blueprints)
│   ├── cradle_base.stl                    # 3D Printable Mesh: Monolithic Finger Sensor Casing (.STL)
│   ├── cradle_stop_10mm.stl               # 3D Printable Mesh: 10mm Distal Stop Insert (.STL)
│   ├── finger_cradle_model.scad           # Fully Parametric OpenSCAD Source Script
│   ├── generate_cradle_stl.py             # Python Automated Mesh Generator for Binary STLs
│   ├── sensor_optical_physics_and_finger_alignment_study.md # Comprehensive Scientific Study
│   ├── finger-cradle-design.html          # MAX30105 3D Cradle CAD Blueprint & Optical Rules
│   ├── hardware_component_and_sensor_guide.md # Sensor Technical Datasheets & Accuracy Specs
│   └── esp32_hardware_and_pinout_guide.md # ESP32 Hardware Pin Allocation & Strapping Pin Rules
│
├── documentation_and_reports/             # Presentation, Guides & Mathematical Derivations
│   ├── BTP_ppt_updated.pptx               # Capstone Mid-Evaluation Presentation Slides
│   ├── calibration_and_regression_guide.md# Linear Regression Derivation & Custom Calibration Guide
│   ├── firmware_code_explanation.md       # Block-by-Block Firmware Architecture Explanation
│   └── project_master_knowledge_prompt.md # Master AI System Prompt & Knowledge Base
│
├── wokwi_simulation/                      # Cloud Browser Circuit Simulation
│   ├── diagram.json                       # Wokwi Electronic Wiring Diagram
│   ├── sketch.ino                         # Simulation Firmware Code
│   ├── libraries.txt                      # Arduino Dependency List
│   └── README.md                          # Step-by-Step Simulation Guide
│
├── research_papers/                       # Foundational Academic Literature
│   ├── CENIM 2022 Paper                   # Suprayitno et al. (MAX30105 & MLX90614)
│   └── IC2IE 2022 Paper                   # Arfianto et al. (IoT Non-Invasive Medical Check-Up)
│
└── assets/                                # Media, diagrams and images
```

---

## ⚡ Quick Navigation

### 1. Optical Finger Cradle 3D CAD & Viewer
* **Interactive 3D WebGL Viewer**: [`mechanical_and_enclosure/cradle_3d_viewer.html`](file:///e:/7%20sem%20project/mechanical_and_enclosure/cradle_3d_viewer.html)
* **Scientific Alignment Study**: [`mechanical_and_enclosure/sensor_optical_physics_and_finger_alignment_study.md`](file:///e:/7%20sem%20project/mechanical_and_enclosure/sensor_optical_physics_and_finger_alignment_study.md)
* **Print-Ready STLs**: [`cradle_base.stl`](file:///e:/7%20sem%20project/mechanical_and_enclosure/cradle_base.stl), [`cradle_lid.stl`](file:///e:/7%20sem%20project/mechanical_and_enclosure/cradle_lid.stl), [`cradle_stop_10mm.stl`](file:///e:/7%20sem%20project/mechanical_and_enclosure/cradle_stop_10mm.stl)

### 2. Main Production Firmware
* File: [`firmware/lolin32_serial_health_monitor/lolin32_serial_health_monitor.ino`](file:///e:/7%20sem%20project/firmware/lolin32_serial_health_monitor/lolin32_serial_health_monitor.ino)
* Targets the **WEMOS LOLIN D32 / ESP32** running at 240 MHz.

### 3. Circuit Schematic & Perfboard Wiring
* **Interactive Vector Schematic**: [`circuit_and_pcb/final_circuit_diagram.html`](file:///e:/7%20sem%20project/circuit_and_pcb/final_circuit_diagram.html)
* **Printable PDF**: [`circuit_and_pcb/circuit diagram.pdf`](file:///e:/7%20sem%20project/circuit_and_pcb/circuit%20diagram.pdf)
* **Interactive Perfboard Solder Guide**: [`circuit_and_pcb/lipid-monitor-perfboard.html`](file:///e:/7%20sem%20project/circuit_and_pcb/lipid-monitor-perfboard.html)

### 4. Hardware Pin Mapping Summary

| Signal | Board Pin | Connected Device | Function |
| :--- | :--- | :--- | :--- |
| **SDA** | **GPIO 21** | MAX30105 &amp; MLX90614 | Shared I2C Data Line (`0x57`, `0x5A`) |
| **SCL** | **GPIO 22** | MAX30105 &amp; MLX90614 | Shared I2C Clock Line (100 kHz) |
| **START** | **GPIO 27** | START Tactile Button | Confirm / Launch 5-Second Scan (Active LOW) |
| **SELECT** | **GPIO 12** | SELECT Tactile Button | Cycle Sex, Weight, Age, Meal (Active LOW) |
| **AUDIO** | **GPIO 14** | PAM8403 `L_IN` | PWM Audio Beeps (via 1kΩ Resistor) |
| **3.3V** | **3V / 3V3** | Sensor VIN Pins | 3.3V DC Regulated Logic Rail |
| **GND** | **GND** | All Modules | Common Reference Ground |
| **5V** | **VIN / USB**| PAM8403 &amp; ESP32 Input | 5.0V DC Main Power Supply |
