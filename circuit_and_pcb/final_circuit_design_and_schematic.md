# System Electrical Schematic & Wiring Schedule (Formal Edition)
**Non-Invasive Lipid & Health Monitoring System**  
*Microcontroller Platform: WEMOS LOLIN32 (ESP32-WROOM-32)*  
*ECE Capstone Project &bull; Formal Engineering Drawing Standards*

---

## 1. Formal System Schematic Diagram (Mermaid)

```mermaid
flowchart LR
    classDef formalBox fill:#ffffff,stroke:#0f172a,stroke-width:1.5px,color:#0f172a;

    subgraph MCU["WEMOS LOLIN32 (ESP32)"]
        direction TB
        PIN_3V["3V (3.3V Out)"]
        PIN_GND["GND (Ground)"]
        PIN_VIN["VIN (5V In)"]
        PIN_SDA["Pin 21 (SDA)"]
        PIN_SCL["Pin 22 (SCL)"]
        PIN_START["Pin 27 (START)"]
        PIN_SEL["Pin 12 (SELECT)"]
        PIN_AUDIO["Pin 14 (AUDIO)"]
    end
    class MCU formalBox;

    subgraph PPG["MAX30105 Optical PPG (0x57)"]
        direction TB
        M_VIN["VIN"]
        M_GND["GND"]
        M_SDA["SDA"]
        M_SCL["SCL"]
    end
    class PPG formalBox;

    subgraph TEMP["MLX90614 IR Temp (0x5A)"]
        direction TB
        T_VIN["VIN"]
        T_GND["GND"]
        T_SDA["SDA"]
        T_SCL["SCL"]
    end
    class TEMP formalBox;

    subgraph BTNS["Tactile Pushbuttons"]
        direction TB
        B_START["START Button (Pin 27 to GND)"]
        B_SEL["SELECT Button (Pin 12 to GND)"]
    end
    class BTNS formalBox;

    subgraph PAM["PAM8403 Class-D Amplifier"]
        direction TB
        PAM_IN["L_IN (Audio In via 1kΩ)"]
        PAM_VCC["+5V (VCC)"]
        PAM_GND["GND"]
        PAM_OUTP["OUT + (L+)"]
        PAM_OUTN["OUT - (L-)"]
    end
    class PAM formalBox;

    subgraph SPK_BOX["Mini Speaker"]
        SPK["8Ω 0.5W–3W Speaker"]
    end
    class SPK_BOX formalBox;

    %% 3.3V Power Rail (Red)
    PIN_3V -->|Red: 3.3V Rail| M_VIN
    PIN_3V -->|Red: 3.3V Rail| T_VIN

    %% 5V Power Rail (Amber)
    PIN_VIN -->|Amber: 5V Rail| PAM_VCC

    %% Ground Rails (Black)
    PIN_GND ---|Black: GND| M_GND
    PIN_GND ---|Black: GND| T_GND
    PIN_GND ---|Black: GND| B_START
    PIN_GND ---|Black: GND| B_SEL
    PIN_GND ---|Black: GND| PAM_GND

    %% Shared I2C Bus (Blue & Green)
    PIN_SDA ===|Blue: SDA Line| M_SDA
    PIN_SDA ===|Blue: Shared SDA| T_SDA
    PIN_SCL ===|Green: SCL Line| M_SCL
    PIN_SCL ===|Green: Shared SCL| T_SCL

    %% Control Pushbuttons (Purple & Brown)
    PIN_START ---|Purple: START| B_START
    PIN_SEL ---|Brown: SELECT| B_SEL

    %% Audio to PAM8403 (Magenta)
    PIN_AUDIO -->|Magenta: PWM Tone| PAM_IN

    %% Speaker Differential Lines (Teal)
    PAM_OUTP -->|Teal: OUT+| SPK
    PAM_OUTN -->|Teal: OUT-| SPK
```

---

## 2. Text-Based Pin-to-Pin Circuit Schematic

```
                          +-----------------------------+
                          |   5V DC POWER SUPPLY (USB)  |
                          +--------------+--------------+
                                         |
                                    +5V  |  GND
                                         v   v
                             +-----------------------+
                             |   WEMOS LOLIN32 ESP32 |
                             |   VIN & GND Pins      |
                             +-----------------------+
                                         |
                            (3.3V Regulated Output)
                                         |
                            +3.3V (Red)  v  GND (Black)
   =============================================================================
                           +3.3V POWER & COMMON GROUND BUS
   =============================================================================
             |              |                 |           |            |
             v              v                 v           v            v
        +---------+    +---------+       +---------+ +---------+       |
        |   VIN   |    |   GND   |       |   VIN   | |   GND   |       |
        |         |    |         |       |         | |         |       |
        |    MAX30105 Optical    |       |    MLX90614 Temp    |       |
        |    (I2C Addr 0x57)     |       |    (I2C Addr 0x5A)  |       |
        |         |    |         |       |         | |         |       |
        |   SDA   |    |   SCL   |       |   SDA   | |   SCL   |       |
        +----+----+    +----+----+       +----+----+ +----+----+       |
             |              |                 |           |            |
             |              |                 |           |            |
             |   (Blue)     |    (Green)      |           |            |
             +--------------+-----------------+-----------|------------+
             |              |                             |            |
             |              +-----------------------------+            |
             |              |                                          |
             v              v                                          |
       +------------+ +------------+                                   |
       |   21 SDA   | |   22 SCL   |                                   |
       | (GPIO 21)  | | (GPIO 22)  |                                   |
       +------------+ +------------+                                   |
       |                           |                                   |
       |       WEMOS LOLIN32       |                                   |
       |       (ESP32 BOARD)       |                                   |
       |                           |                                   |
       +------------+ +------------+                                   |
       |   Pin 27   | |   Pin 12   |                                   |
       |  (START)   | |  (SELECT)  |                                   |
       +-----+------+ +-----+------+                                   |
             |              |                                          |
             | (Purple)     | (Brown)                                  |
             v              v                                          |
        +---------+    +---------+                                     |
        |  START  |    | SELECT  |                                     |
        | BUTTON  |    | BUTTON  |                                     |
        +----+----+    +----+----+                                     |
             |              |                                          |
             +--------------+------------------------------------------+
             |
             v
       [ COMMON GND ]
                                          +-----------------------+
                                          |   Pin 14 (AUDIO)      |
                                          +-----------+-----------+
                                                      |
                                                      | (Magenta) via 1kΩ Resistor
                                                      v
                                          +-----------------------+
                                          | PAM8403 CLASS-D AMP   |
                                          | IN  : Pin 14          |
                                          | VCC : +5V Rail        |
                                          | GND : Common GND      |
                                          | OUT+: Speaker (+)     |
                                          | OUT-: Speaker (-)     |
                                          +-----------+-----------+
                                                      |
                                                      | (Teal Differential Lines)
                                                      v
                                          +-----------------------+
                                          | 8Ω 0.5W - 3W SPEAKER  |
                                          +-----------------------+
```

---

## 3. Hardware Pin Connection Schedule

| Component Name | Module Pin | ESP32 Board Pin | Wire Color | Signal Function & Electrical Notes |
| :--- | :--- | :--- | :--- | :--- |
| **MAX30105 (Optical PPG)** | `VIN` | **`3V`** (3.3V Out) | **Red** | 3.3V DC logic power rail |
| **MAX30105 (Optical PPG)** | `GND` | **`GND`** | **Black** | Common system reference ground |
| **MAX30105 (Optical PPG)** | `SDA` | **`21 SDA`** (GPIO 21) | **Blue** | Shared bidirectional I2C data bus (Address `0x57`) |
| **MAX30105 (Optical PPG)** | `SCL` | **`22 SCL`** (GPIO 22) | **Green** | Shared I2C clock line (100 kHz standard mode) |
| **MLX90614 (IR Body Temp)**| `VIN` | **`3V`** (3.3V Out) | **Red** | 3.3V DC logic power rail |
| **MLX90614 (IR Body Temp)**| `GND` | **`GND`** | **Black** | Common system reference ground |
| **MLX90614 (IR Body Temp)**| `SDA` | **`21 SDA`** (GPIO 21) | **Blue** | Shared bidirectional I2C data bus (Address `0x5A`) |
| **MLX90614 (IR Body Temp)**| `SCL` | **`22 SCL`** (GPIO 22) | **Green** | Shared I2C clock line (100 kHz standard mode) |
| **PAM8403 Audio Amp** | `L_IN` | **`14`** (GPIO 14) | **Magenta** | PWM square-wave tone (via 1kΩ series damping resistor) |
| **PAM8403 Audio Amp** | `+5V / VCC` | **`VIN`** (5V Rail) | **Amber** | 5.0V DC supply input for power amplifier stage |
| **PAM8403 Audio Amp** | `GND` | **`GND`** | **Black** | Common system reference ground |
| **PAM8403 Audio Amp** | `L_OUT +` | Speaker `(+)` | **Teal** | Bridge-Tied Load (BTL) speaker differential (+) |
| **PAM8403 Audio Amp** | `L_OUT -` | Speaker `(-)` | **Teal** | Bridge-Tied Load (BTL) speaker differential (-) &bull; *Never short to GND* |
| **Mini Speaker (8Ω)** | `(+)` &amp; `(-)` | PAM8403 `OUT+ / -` | **Teal** | 8Ω 0.5W–3W speaker for audible micro-beeps |
| **START Button** | Pin 1 | **`27`** (GPIO 27) | **Purple** | Digital input (`INPUT_PULLUP`), active LOW (Confirm/Run) |
| **START Button** | Pin 2 | **`GND`** | **Black** | Connects to Ground when pressed |
| **SELECT Button** | Pin 1 | **`12`** (GPIO 12) | **Brown** | Digital input (`INPUT_PULLUP`), active LOW (Cycle options) |
| **SELECT Button** | Pin 2 | **`GND`** | **Black** | Connects to Ground when pressed |
| **Power Supply Input** | 5V DC | **`VIN`** | **Amber** | 5.0V input from USB or LM2596 buck converter |

---

## 4. Engineering Drawing Metadata (Title Block)
* **Title**: Non-Invasive Lipid & Health Monitoring System Electrical Schematic
* **Platform**: WEMOS LOLIN32 / ESP32-WROOM-32
* **Revision**: 1.0 (Final Academic Defense)
* **Team**: Dhruv Goyal & Rishabh Saxena
* **Drawing Sheet**: Open [`final_circuit_diagram.html`](file:///e:/7%20sem%20project/final_circuit_diagram.html) for vector print/export.
