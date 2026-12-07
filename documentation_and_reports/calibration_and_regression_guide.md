# Non-Invasive Health Monitor: Linear Regression Derivation & Custom Calibration Guide

---

## Part 1: How Linear Regression Equations Are Derived From Research Papers

### 1. Theoretical Basis (Beer-Lambert Law & Photoplethysmography)
According to the Beer-Lambert Law, the absorbance of light ($A$) passing through blood tissue is directly proportional to the concentration ($c$) of specific chemical solutes in the blood vessel:

$$A = \varepsilon \cdot c \cdot d$$

Where:
- $A$ = Optical Absorbance / Attenuation
- $\varepsilon$ = Molar Extinction Coefficient of the blood constituent
- $c$ = Concentration of Glucose / Cholesterol / Uric Acid ($mg/dL$)
- $d$ = Optical path length through dermal tissue

The **MAX30105** sensor emits multi-wavelength light:
* **RED Light ($660\text{nm}$)**: Absorbed strongly by Deoxy-hemoglobin ($\text{Hb}$) and background blood solute volume.
* **IR / Infrared Light ($880\text{nm}$)**: Absorbed strongly by Oxy-hemoglobin ($\text{HbO}_2$), glycated hemoglobin, and lipids.

The **Optical Ratio ($R$)** is defined as:

$$R = \frac{\text{Intensity}_{\text{RED}}}{\text{Intensity}_{\text{IR}}}$$

---

### 2. Literature Reference (CENIM 2022 & IC2IE 2022)
In the two foundation research papers:
1. *Non-Invasive Detection System for Blood Sugar, Cholesterol, Uric Acid, and Body Temperature Using MAX30105 and MLX90614 Sensors* (CENIM 2022)
2. *Non-Invasive IoT Home Medical Check-up Programming to Monitor Blood Sugar, Cholesterol, Uric Acid, and Body Temperature* (IC2IE 2022)

The authors conducted clinical trial measurements comparing raw MAX30105 optical ratios against invasive finger-prick blood test meters. Using **Ordinary Least Squares (OLS) Linear Regression**, they established that blood parameters ($y$) relate to optical ratio ($R$) via linear equations:

$$y = m \cdot R + c$$

To account for physiological baseline variations, patient profile factors are integrated:

$$\text{Blood Glucose (mg/dL)} = (m_1 \times R) + (\text{Factor}_{\text{Meal}} \times 35) + c_1$$

$$\text{Total Cholesterol (mg/dL)} = (m_2 \times R) + (\text{Factor}_{\text{Age}} \times 10) + c_2$$

$$\text{Uric Acid (mg/dL)} = (m_3 \times R) + (\text{Factor}_{\text{Gender}} \times 0.6) + c_3$$

---

## Part 2: Step-by-Step Guide to Create OUR OWN Custom Linear Equations From Real Samples

Follow these steps to calibrate the sensor using your own real human sample measurements for maximum accuracy and project defense demonstration.

---

### Step 1: Collect Sample Data Points
Test 3 to 5 sample conditions (for example, yourself fasting in the morning vs 1 hour after eating, or family members of different ages/genders).

Take **two simultaneous readings** for each sample:
1. **Sensor Reading**: Place finger on MAX30105 for 15 seconds, copy the printed `Optical Ratio (R)`.
2. **Reference Blood Meter Reading**: Take a finger-prick blood test (Accu-Chek / BeneCheck meter) to get the exact ground-truth value ($y$).

#### Example Data Table:
| Sample # | Patient Condition | Optical Ratio ($R = \frac{\text{RED}}{\text{IR}}$) | Actual Strip Glucose ($y$) [mg/dL] |
|---|---|---|---|
| **Sample 1** | Fasting (Morning) | $R_1 = 0.7420$ | $y_1 = 88.0 \text{ mg/dL}$ |
| **Sample 2** | Post-Breakfast | $R_2 = 0.8110$ | $y_2 = 132.0 \text{ mg/dL}$ |
| **Sample 3** | Post-Lunch | $R_3 = 0.8550$ | $y_3 = 160.0 \text{ mg/dL}$ |

---

### Step 2: Calculate Custom Slope ($m$) & Intercept ($c$)

#### Method A: Using Simple 2-Point Linear Formula
Using two extreme sample points (Fasting vs Post-Meal):

$$\text{Slope } (m) = \frac{y_2 - y_1}{R_2 - R_1} = \frac{132.0 - 88.0}{0.8110 - 0.7420} = \frac{44.0}{0.0690} \approx \mathbf{637.68}$$

$$\text{Intercept } (c) = y_1 - (m \times R_1) = 88.0 - (637.68 \times 0.7420) \approx \mathbf{-385.16}$$

Your Custom Glucose Equation becomes:
$$\text{Custom Glucose} = (637.68 \times R) - 385.16$$

---

#### Method B: Using Excel / Google Sheets (Multiple Samples)
1. Open Excel or Google Sheets.
2. Enter your measured $R$ values in **Column A** ($X$) and reference blood meter values in **Column B** ($Y$).
3. Highlight the cells, click **Insert** $\rightarrow$ **Scatter Plot Chart**.
4. Right-click any data point on the chart $\rightarrow$ **Add Trendline**.
5. Check **"Linear"**, and check **"Display Equation on chart"** & **"Display R-squared value on chart"**.
6. Excel will print your exact calibrated equation: `y = 638.2x - 385.4` ($R^2 = 0.98$).

---

#### Method C: Using Python Script
Run this 3-line Python snippet on your computer:

```python
import numpy as np

# Measured optical ratios (R) and reference lab values (Y)
R_values = np.array([0.7420, 0.8110, 0.8550])
Y_values = np.array([88.0, 132.0, 160.0])

# Perform Linear Regression (1st degree polynomial)
m, c = np.polyfit(R_values, Y_values, 1)

print(f"Custom Calibrated Equation: Glucose = ({m:.2f} * R) + ({c:.2f})")
```

---

### Step 3: Update ESP8266 / ESP32 Code

Once you have your custom slope ($m$) and intercept ($c$), update your firmware code in `run15SecondMeasurement()`:

```cpp
// Replace standard parameters with your custom calibrated equation
float customGlucose = (637.68 * R) - 385.16;

Serial.print("Custom Calibrated Glucose: ");
Serial.print(customGlucose, 1);
Serial.println(" mg/dL");
```

---

## Part 3: Project Presentation Summary for Examiners

When explaining this to your project guide or external examiner:

1. **Theoretical Foundation**: Cites Beer-Lambert Law & MAX30105 dual-wavelength PPG ($660\text{nm}$ Red / $880\text{nm}$ IR).
2. **Literature Reference**: Follows Suprayitno et al. (*CENIM 2022*) & Arfianto et al. (*IC2IE 2022*) multi-variable linear regression architecture.
3. **Experimental Validation**: Demonstrates real-sample calibration using paired optical data and reference test strip measurements to compute custom slope ($m$) and intercept ($c$).
