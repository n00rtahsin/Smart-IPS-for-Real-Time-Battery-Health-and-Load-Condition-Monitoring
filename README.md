# Smart-IPS-for-Real-Time-Battery-Health-and-Load-Condition-Monitoring
# ⚡ Smart IPS: The IoT-Enabled Power Guardian

> *Bringing power backup systems out of the dark ages with real-time analytics, predictive diagnostics, and web-based control.*[cite: 1]

## 🚀 The Vision

Traditional inverters keep the lights on, but they leave you in the dark about their internal health[cite: 1]. This project introduces a cutting-edge hybrid power backup system built around the **ESP32 microcontroller** that doesn't just store energy—it understands it[cite: 1]. By integrating the Internet of Things (IoT), this system provides early warnings for battery failures, optimizes energy usage, and gives you total remote control over your power ecosystem[cite: 1]. 

## ✨ Superpowers (Core Features)

*   **🔮 Predictive Diagnostics:** Calculates the internal resistance of the battery using voltage drop analysis to flag aging batteries and predict failures before they happen[cite: 1].
*   **📊 Dual-Domain Real-Time Monitoring:** Continuously tracks both AC parameters (grid/load) and DC parameters (battery health) simultaneously[cite: 1].
*   **🛡️ Proactive Armor:** Safeguards your hardware with overload protection (trips if current exceeds ~1.3A or 280W-300W), short-circuit detection, low-voltage cutoff, and thermal throttling[cite: 1].
*   **🌐 Wireless Command Center:** Features an asynchronous, localized web interface built with HTML5, CSS3, and JavaScript for live load curve visualization and instant control[cite: 1]. 

## 🛠️ Under the Hood (Architecture)

### Hardware Backbone
*   **The Brain:** ESP32 Microcontroller[cite: 1].
*   **Power Conversion:** A custom H-Bridge inverter utilizing MOSFETs for highly efficient DC-to-AC conversion[cite: 1].
*   **Sensors:**
    *   `PZEM-004T` (communicating via UART) for tracking AC voltage, current, active power, and energy consumption[cite: 1].
    *   `INA219` (communicating via I2C) for high-side DC monitoring of battery voltage, current, and State of Charge (SOC)[cite: 1].
*   **Failsafe:** Relay modules acting as an automated kill-switch to disconnect loads during faults[cite: 1].

### Software Magic
*   **Real-Time Data Streaming:** Utilizes AJAX to asynchronously fetch JSON data every 1.5 to 2 seconds, ensuring live updates without clunky page refreshes[cite: 1].
*   **Flash Storage:** The entire UI is efficiently stored directly in the ESP32's flash memory using `PROGMEM` to optimize resources[cite: 1].
*   **Data Visualization:** Integrates the Chart.js library to plot beautiful, real-time graphs of power consumption and efficiency[cite: 1].

## 📈 Performance Snapshot

During initial prototyping with a 12V 1.3Ah lead-acid battery, the system demonstrated a highly consistent **80% power conversion efficiency** across varying load conditions of 100W, 150W, and 200W[cite: 1]. *Note: Actual AC output voltage under heavier loads requires further tuning to maintain the simulated 220V target*[cite: 1].

## 🌌 Future Horizons

*   ☁️ **Cloud Integration:** Upgrading from local Wi-Fi to global IoT platforms like Blynk or Adafruit IO for worldwide access and alerts[cite: 1].
*   🧠 **Machine Learning:** Enhancing diagnostic algorithms to dynamically adjust system settings and predict battery degradation based on complex historical trends[cite: 1].
*   🏠 **Smart Home Sync:** Intelligently prioritizing critical appliances (like medical equipment or refrigerators) during low-battery scenarios while temporarily shedding non-essential loads[cite: 1].

---

**👨‍💻 Lead Author:** Md Nazmun Nur[cite: 1]  
**🏛️ Institution:** Department of Electrical and Electronics Engineering, American International University Bangladesh (AIUB)[cite: 1]
