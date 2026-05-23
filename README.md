<div align="center">

<br/>

```
███████╗███╗   ███╗ █████╗ ██████╗ ████████╗    ██╗██████╗ ███████╗
██╔════╝████╗ ████║██╔══██╗██╔══██╗╚══██╔══╝    ██║██╔══██╗██╔════╝
███████╗██╔████╔██║███████║██████╔╝   ██║       ██║██████╔╝███████╗
╚════██║██║╚██╔╝██║██╔══██║██╔══██╗   ██║       ██║██╔═══╝ ╚════██║
███████║██║ ╚═╝ ██║██║  ██║██║  ██║   ██║       ██║██║     ███████║
╚══════╝╚═╝     ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝       ╚═╝╚═╝     ╚══════╝
```

# ⚡ Smart IPS — Real-Time Battery Health & Load Condition Monitor

**An ESP32-powered IoT Inverter Power System with Predictive Battery Diagnostics, Dual-Domain Sensing, and a Live Web Dashboard.**

<br/>

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg?style=for-the-badge)](https://opensource.org/licenses/MIT)
[![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue?style=for-the-badge&logo=espressif)](https://www.espressif.com/)
[![Language: C++](https://img.shields.io/badge/Language-C%2B%2B-red?style=for-the-badge&logo=cplusplus)](https://isocpp.org/)
[![IDE: Arduino](https://img.shields.io/badge/IDE-Arduino-teal?style=for-the-badge&logo=arduino)](https://www.arduino.cc/)
[![Status: Active](https://img.shields.io/badge/Status-Active-brightgreen?style=for-the-badge)]()

<br/>

> *"Traditional inverters keep the lights on — but leave you in the dark about their own health. Smart IPS changes that."*

<br/>

[🚀 Quick Start](#-quick-start) · [📐 Architecture](#-system-architecture) · [✨ Features](#-features) · [🛠️ Hardware](#%EF%B8%8F-hardware-setup) · [💻 Software](#-software--firmware) · [📊 Dashboard](#-web-dashboard) · [🔮 Roadmap](#-roadmap)

---

</div>

<br/>

## 🔭 Overview

The **Smart IPS** is an IoT-enabled, ESP32-based Intelligent Power System (Inverter/UPS) that goes beyond simply supplying backup power. It continuously watches over both your AC grid and your DC battery, crunches real-time analytics, and presents everything — voltage curves, State of Charge (SOC), State of Health (SOH), internal resistance, load profiles — through a responsive web dashboard accessible from any device on your local network.

Where conventional inverters are black boxes, Smart IPS gives you **complete observability** of your power backup ecosystem — from the grid at the wall to the battery in the cabinet.

<br/>

## ✨ Features

### 🔮 Predictive Battery Diagnostics
- **State of Health (SOH)** estimation using a hybrid Coulomb Counting + Open Circuit Voltage model
- **Internal resistance** measurement via voltage-drop-under-load analysis — the earliest indicator of battery aging
- **Capacity fade** tracking to know exactly how much usable energy remains compared to the battery's original spec
- Automatic health flags: `Excellent` → `Good` → `Fair` → `Weak — Monitor Closely` → `Critical — Replace Soon`

### 📡 Dual-Domain Real-Time Monitoring
- **AC Side (PZEM-004T):** Voltage, current, active power, energy (kWh), frequency, and power factor
- **DC Side (INA219):** Battery voltage, charge/discharge current, power, SOC, and SOH
- AJAX polling every **1.5 – 2 seconds** for truly live readings without page refreshes

### 🛡️ Multi-Layer Fault Protection
| Protection Type | Trigger Condition | Response |
|---|---|---|
| Overload | Current > ~1.3 A / Power > 280–300 W | Relay trip + alert |
| Short Circuit | Instantaneous overcurrent spike | Relay trip + alert |
| Low Voltage Cutoff | Battery below safe threshold (10.5 V) | Load disconnect |
| Thermal Throttling | Temperature sensor trigger *(future)* | Power derating |

### 🌐 Wireless Web Dashboard
- Hosted directly on the ESP32 — no cloud, no app, no subscription
- Built with **HTML5, CSS3, JavaScript + Chart.js**
- Real-time animated load curves for voltage, current, power, SOC, and power factor
- Relay on/off control from any browser
- Full UI stored in ESP32 flash via `PROGMEM` / SPIFFS — zero external server needed

### 📈 Advanced Load Analytics
- Peak power, average power, and load factor tracking
- Voltage drop rate (mV/s) under varying load conditions
- Discharge profile curve (Voltage vs. SOC) built live during operation
- Depth of Discharge (DoD) and cycle count estimation

<br/>

## 📐 System Architecture

```
                        ┌──────────────────────────────────────┐
                        │           SMART IPS SYSTEM           │
                        └──────────────────────────────────────┘

  ┌────────────┐   AC   ┌──────────────┐    UART    ┌──────────────────┐
  │  AC Mains  │───────▶│  PZEM-004T   │──────────▶│                  │
  │  (Grid)    │        │  AC Sensor   │            │                  │
  └────────────┘        └──────────────┘            │   ESP32          │
                                                    │   MCU            │
  ┌────────────┐  DC    ┌──────────────┐    I2C     │                  │
  │  12V Lead- │───────▶│   INA219     │──────────▶│  (Brain)         │
  │  Acid Batt.│        │  DC Sensor   │            │                  │
  └────────────┘        └──────────────┘            │                  │
                                                    └────────┬─────────┘
  ┌────────────┐  PWM   ┌──────────────┐                    │
  │  H-Bridge  │◀───────│ MOSFET Drive │◀───────────────────┤
  │  Inverter  │        │  (DC→AC)     │                    │
  └─────┬──────┘        └──────────────┘                    │
        │                                                   │
        │ AC Out           ┌──────────────────┐   Wi-Fi     │
        └────────────────▶│  Relay Module    │◀────────────┤
                           │  (Load Switch)   │             │
                           └──────────────────┘             │
                                                            │
                           ┌──────────────────┐   HTTP      │
                           │  Web Browser     │◀────────────┘
                           │  (Dashboard)     │  AsyncWebServer
                           └──────────────────┘  + JSON API
```

<br/>

## 🛠️ Hardware Setup

### Bill of Materials

| # | Component | Specification | Role |
|---|---|---|---|
| 1 | **ESP32 Dev Board** | 38-pin, Dual-core 240 MHz | System brain & Wi-Fi host |
| 2 | **PZEM-004T v3.0** | 100A, UART | AC voltage, current, power, energy, frequency, PF |
| 3 | **INA219 Module** | 0.1 Ω shunt, I2C (0x40) | DC battery voltage, current, power |
| 4 | **H-Bridge (MOSFET)** | IRF3205 or similar | DC → AC conversion |
| 5 | **Relay Module** | 5V, 10A | Load isolation & protection |
| 6 | **12V Lead-Acid Battery** | 12V, ≥ 7 Ah | Primary energy storage |
| 7 | **Step-Down Converter** | 12V → 5V, 3A | Logic power supply |
| 8 | **Current Shunt** | Match INA219 rating | DC current sensing |

### Pin Map (ESP32)

| ESP32 Pin | Connected To | Protocol |
|---|---|---|
| `GPIO 16` (RX2) | PZEM-004T TX | UART |
| `GPIO 17` (TX2) | PZEM-004T RX | UART |
| `GPIO 21` (SDA) | INA219 SDA | I2C |
| `GPIO 22` (SCL) | INA219 SCL | I2C |
| `GPIO 5` | Relay IN | Digital OUT |

### Wiring Diagram

The interactive HTML connection diagram is included in the repository:

```
📂 connection diagram.html   ← Open in any browser for the full interactive schematic
```

> ⚠️ **Safety Notice:** This project deals with mains AC voltage. Ensure proper insulation, fusing, and enclosure before connecting to the grid. Use appropriate safety standards for your region.

<br/>

## 💻 Software & Firmware

### Prerequisites

Install the following in **Arduino IDE** (v1.8.x or v2.x) with the **ESP32 board package**:

```
Tools → Board Manager → Search "esp32" → Install "esp32 by Espressif Systems"
```

### Required Libraries

Install all via **Sketch → Include Library → Manage Libraries**:

| Library | Version | Purpose |
|---|---|---|
| `Adafruit INA219` | ≥ 1.2.0 | DC battery current/voltage sensor |
| `PZEM004Tv30` | ≥ 1.1.4 | AC power monitoring |
| `ESPAsyncWebServer` | ≥ 1.2.3 | Non-blocking async HTTP server |
| `AsyncTCP` | ≥ 1.1.1 | Dependency for ESPAsyncWebServer |
| `ArduinoJson` | ≥ 6.21.0 | JSON serialization for API responses |

> **Note:** `ESPAsyncWebServer` and `AsyncTCP` are best installed manually from GitHub as they may not be in the library manager.

### Configuration (Before Flashing)

Open `improved_ips.ino` and update these constants at the top of the file:

```cpp
// ── Wi-Fi ───────────────────────────────────────────────
const char *ssid     = "YOUR_SSID";
const char *password = "YOUR_PASSWORD";

// ── Battery Specs (customize for your battery pack) ─────
#define BATTERY_NOMINAL_VOLTAGE   12.0   // V
#define BATTERY_FULL_VOLTAGE      13.8   // V (fully charged)
#define BATTERY_EMPTY_VOLTAGE     10.5   // V (minimum safe)
#define BATTERY_NOMINAL_CAPACITY  100.0  // Ah

// ── Health Thresholds ────────────────────────────────────
#define MAX_INTERNAL_RESISTANCE      0.15  // Ω  — warn above this
#define CRITICAL_INTERNAL_RESISTANCE 0.25  // Ω  — critical above this

// ── Simulation Mode ──────────────────────────────────────
bool simulationMode = true;   // ← Set to FALSE for real sensors
```

### 🚀 Quick Start

```bash
# 1. Clone the repository
git clone https://github.com/n00rtahsin/Smart-IPS-for-Real-Time-Battery-Health-and-Load-Condition-Monitoring.git

# 2. Open the firmware
#    File → Open → improved_ips.ino

# 3. Configure credentials & battery specs (see above)

# 4. Select your board
#    Tools → Board → "ESP32 Dev Module"
#    Tools → Upload Speed → 115200

# 5. Upload
#    Click ▶ Upload

# 6. Open Serial Monitor (115200 baud) — watch for:
#    "WiFi Connected!"
#    "IP Address: 192.168.x.x"

# 7. Open your browser and navigate to that IP address
#    → Dashboard loads immediately ✓
```

### Simulation Mode

The firmware ships with **`simulationMode = true`**, which generates realistic synthetic data so you can explore the full dashboard without any hardware. The simulation:
- Alternates between **AC mains** and **inverter mode** every 2 minutes
- Applies a real lead-acid discharge curve against SOC
- Adds randomized noise and sinusoidal load variation
- Tracks energy accumulation (kWh)

Switch to `false` only when physical sensors are wired and verified.

<br/>

## 📊 Web Dashboard

The dashboard is served directly from the ESP32 and renders live in your browser with zero external dependencies (Chart.js is CDN-linked).

### Dashboard Sections

**⚡ AC Grid Panel**
```
Voltage (V)  |  Current (A)  |  Active Power (W)  |  Energy (kWh)
Frequency (Hz)  |  Power Factor  |  Grid Status (Online / Inverter)
```

**🔋 Battery Health Panel**
```
Terminal Voltage  |  Charge / Discharge Current  |  SOC % (gauge)
SOH %  |  Internal Resistance (Ω)  |  Health Status Badge
Capacity Fade %  |  Measured Capacity (Ah)  |  Depth of Discharge %
```

**📈 Live Curve Charts** *(Chart.js, updates every 1.5 – 2 s)*
- Battery: Voltage curve, Current curve, Power curve, SOC trend
- AC: Voltage curve, Current curve, Power curve, Power Factor trend
- Discharge Profile: Voltage vs. SOC scatter (builds during discharge)

**⚙️ Control Panel**
- Relay toggle (ON / OFF) with instant feedback
- System uptime counter
- Wi-Fi RSSI indicator

### API Endpoints

The ESP32 exposes a clean JSON REST API:

| Endpoint | Method | Description |
|---|---|---|
| `/` | `GET` | Full HTML dashboard |
| `/api/data` | `GET` | Live metrics (AC + DC + system) |
| `/api/curves` | `GET` | Historical array data for charting |
| `/api/relay` | `POST` | Control relay (`state=on` / `state=off`) |

**Sample `/api/data` response:**
```json
{
  "ac": {
    "voltage": 230.8, "current": 2.45, "power": 565.5,
    "energy": 0.012, "frequency": 50.0, "powerFactor": 0.96,
    "available": true
  },
  "battery": {
    "voltage": 12.84, "current": 3.5, "soc": 78.2, "soh": 91.5,
    "internalResistance": 0.09, "healthStatus": "Good",
    "chargeStatus": "Charging", "peakPower": 68.4, "loadFactor": 73.1
  },
  "system": {
    "relayState": true, "uptime": 3612, "wifiRSSI": -52
  }
}
```

<br/>

## 📈 Performance Results

Initial prototype testing with a **12V, 1.3 Ah lead-acid battery** demonstrated:

| Load (W) | Conversion Efficiency | AC Output Voltage | Observation |
|---|---|---|---|
| 100 W | ~80% | ~188.5 V | Stable output |
| 150 W | ~80% | ~187.2 V | Stable output |
| 200 W | ~80% | ~185.8 V | Minor droop observed |

> **Note:** Output voltage regulation under heavy loads requires PWM tuning for tighter 220 V target maintenance. This is an active area for improvement.

<br/>

## 🔮 Roadmap

The following enhancements are planned for future versions:

- ☁️ **Cloud Telemetry** — Push metrics to Blynk, Adafruit IO, ThingSpeak, or MQTT for remote access and mobile alerts
- 📱 **Mobile App Interface** — Dedicated React Native or Flutter app for push notifications and remote control
- 🧠 **Machine Learning Diagnostics** — Train an LSTM or gradient-boosted model on historical discharge curves to predict battery end-of-life with precision
- 🏠 **Smart Load Prioritization** — Automatically shed non-critical loads during low SOC while keeping medical or refrigeration appliances active
- 🌡️ **Temperature Integration** — Add DS18B20 sensor for real battery temperature compensation in SOC/SOH models
- 🔄 **Multi-Battery Support** — Monitor battery banks with multiple INA219 nodes on the I2C bus
- 🔒 **Authentication** — Add password-protected web dashboard for deployments on shared networks
- 📤 **OTA Updates** — Over-the-Air firmware flashing via ArduinoOTA or ESP-IDF

<br/>

## 📂 Repository Structure

```
Smart-IPS-for-Real-Time-Battery-Health-and-Load-Condition-Monitoring/
│
├── 📄 improved_ips.ino          # Main firmware (ESP32 C++/Arduino)
│                                 # ├── BatteryHealthMonitor class
│                                 # ├── PZEM-004T AC sensing
│                                 # ├── INA219 DC sensing
│                                 # ├── AsyncWebServer handlers
│                                 # └── Embedded HTML dashboard
│
├── 🌐 ips.html                  # Standalone dashboard (for browser preview)
├── 🌐 connection diagram.html   # Interactive hardware wiring diagram
├── 🎬 demo vedio.mp4            # System demonstration video
├── 📄 README.md                 # This file
└── 📜 LICENSE                   # MIT License
```

<br/>

## 🤝 Contributing

Contributions are warmly welcome — whether it's a bug fix, new sensor driver, UI improvement, or cloud integration. Here's how:

1. **Fork** this repository
2. **Create a feature branch:** `git checkout -b feature/cloud-telemetry`
3. **Commit your changes:** `git commit -m "feat: add MQTT telemetry to Mosquitto broker"`
4. **Push to the branch:** `git push origin feature/cloud-telemetry`
5. **Open a Pull Request** with a clear description of what you changed and why

Please open an **Issue** first for large changes to discuss the approach before investing time in implementation.

<br/>

## 📜 License

This project is released under the **MIT License** — you are free to use, modify, and distribute it for any purpose, commercial or personal, with attribution.

See [`LICENSE`](LICENSE) for full terms.

<br/>

## 👨‍💻 Author

<div align="center">

**Md Nazmun Nur**

*Electrical Engineering · IoT & Power Systems*

[![GitHub](https://img.shields.io/badge/GitHub-n00rtahsin-black?style=flat-square&logo=github)](https://github.com/n00rtahsin)

</div>

<br/>

---

<div align="center">

*If this project helped you, a ⭐ star on GitHub goes a long way — it helps others discover the work.*

**Built with ⚡ and curiosity in Bangladesh**

</div>
