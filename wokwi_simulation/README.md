# Wokwi Simulation Guide for Non-Invasive Lipid & Health Monitoring System

Follow these simple steps to run your complete circuit simulation on **Wokwi.com**.

---

## Step 1: Open Wokwi
1. Go to **[https://wokwi.com](https://wokwi.com)** in your web browser.
2. Click on **ESP32** under "Start a New Project".

---

## Step 2: Add Required Libraries
1. On the left pane of Wokwi, click on the **Library Manager** (the `Library Manager` tab or `libraries.txt`).
2. Add the following library names (or copy-paste from `libraries.txt`):
   - `LiquidCrystal_I2C`

---

## Step 3: Set Up the Diagram (Circuit & Wiring)
1. In Wokwi, click on the `diagram.json` tab on the right side.
2. Replace all its content with the code from [`wokwi_simulation/diagram.json`](file:///e:/7%20sem%20project/wokwi_simulation/diagram.json).

---

## Step 4: Paste Firmware Code
1. Click on the `sketch.ino` tab.
2. Replace all code with the complete C++ firmware code from [`wokwi_simulation/sketch.ino`](file:///e:/7%20sem%20project/wokwi_simulation/sketch.ino).

---

## Step 5: Start Simulation & Interact
1. Click the green **"Play" (Start Simulation)** button at the top of Wokwi.
2. **Interactive Controls**:
   - Press **SET Button** (`GPIO 14`) to cycle through options (*Fasting/Post-meal*, *Age Group*, *Gender*).
   - Press **START Button** (`GPIO 27`) to confirm selections and trigger the test.
   - Adjust the **Potentiometers** (PPG Sensor & Temperature inputs) to simulate different blood glucose, cholesterol, uric acid, and temperature levels!
   - Watch the **20x4 LCD** display live progress and final diagnostic results (`[OK]`, `[HI]`, `[FEVER]`).
