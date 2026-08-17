# ATmega328P Automated Hydroponic Tomato Controller

An open-source, standalone microcontroller PCB and embedded control system designed to automate water circulation, safety monitoring, and PID-controlled nutrient dosing for hydroponic tomato crops.

---

## Key Features

* **Onboard ATmega328P MCU:** Standalone design featuring dedicated power filtering, crystal oscillator, USB-C interface, and ICSP programming header.
* **Tomato-Optimized Dosing Engine:** Pre-calibrated for heavy-feeding fruiting crops (Target **EC: 2.2 mS/cm**, Target **pH: 6.0**).
* **Discrete PID Control:** Prevents nutrient overshoot by calculating precise dosing pump pulse durations based on concentration drift over time.
* **Hardware Safety Interlocks:** Instant emergency pump shutdown triggered by low reservoir water levels to prevent motor dry-burning.
* **Noise-Filtered Analog Sensing:** Software median-averaging filter to eliminate electrical noise on pH and EC sensor lines.

---

## Hardware Architecture

| Component | Function |
| :--- | :--- |
| **ATmega328P-PU** | Main 8-bit Microcontroller running at 16 MHz |
| **CH340C** | USB-to-Serial converter for simple USB-C flashing |
| **Relay Driver Channel 1** | Controls 12V Main Circulation Water Pump |
| **Relay Driver Channel 2** | Controls 12V Peristaltic Nutrient Dosing Pump |
| **Analog Interface** | Isolated signal routing for pH and EC/TDS probes |

---

## Pin Mapping

```text
[ ATmega328P ]
  ├─ A0 ──────────► Analog pH Sensor Input
  ├─ A1 ──────────► Analog EC/TDS Sensor Input
  ├─ D2 (Digital) ─► Water Level Float Switch (Internal Pullup)
  ├─ D3 (Digital) ─► Main Circulation Pump Relay
  └─ D4 (Digital) ─► Nutrient Dosing Pump Relay
