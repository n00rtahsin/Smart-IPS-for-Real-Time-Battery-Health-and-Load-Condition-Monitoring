/*
 * Smart IPS Monitoring System with Advanced Battery Health Analytics
 * Features: Load Curve Analysis, SOC/SOH Estimation, Real-time Monitoring
 * Author: Professional IPS Monitor
 * Version: 2.0
 */

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <PZEM004Tv30.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <SPIFFS.h>

// ==================== CONFIGURATION ====================
// Wi-Fi Credentials
const char *ssid = "Loki";
const char *password = "12345678gt";

// Pin Definitions
#define RELAY_PIN 5
#define INA219_I2C_ADDR 0x40

// Battery Specifications (Customize for your battery)
#define BATTERY_NOMINAL_VOLTAGE 12.0  // Volts
#define BATTERY_FULL_VOLTAGE 13.8     // Fully charged voltage
#define BATTERY_EMPTY_VOLTAGE 10.5    // Minimum safe voltage
#define BATTERY_NOMINAL_CAPACITY 100.0 // Amp-hours
#define MAX_INTERNAL_RESISTANCE 0.15   // Ohms (threshold for healthy battery)
#define CRITICAL_INTERNAL_RESISTANCE 0.25 // Ohms (battery replacement needed)

// Timing Constants
#define SAMPLE_INTERVAL 1000          // 1 second
#define HEALTH_CHECK_INTERVAL 300000  // 5 minutes
#define DATA_POINTS_MAX 100           // Historical data points
#define CURVE_DATA_POINTS 60          // 60 points for 1-minute curves
#define DISCHARGE_CURVE_POINTS 50     // Discharge profile points
#define LOAD_PROFILE_POINTS 100       // Load profile analysis

// ==================== HARDWARE INSTANCES ====================
PZEM004Tv30 pzem(&Serial2, 16, 17);
Adafruit_INA219 ina219;
AsyncWebServer server(80);

// ==================== BATTERY HEALTH CLASS ====================
class BatteryHealthMonitor {
private:
    // Battery State Variables
    float voltage;
    float current;
    float power;
    float cumulativeAh;           // Coulomb counting
    float stateOfCharge;          // 0-100%
    float stateOfHealth;          // 0-100%
    float internalResistance;
    float temperature;            // Future: add temp sensor
    
    // Load Curve Analysis
    float voltageUnderLoad[10];
    float currentUnderLoad[10];
    int loadCurveIndex;
    
    // Historical Data
    float resistanceHistory[20];
    float capacityHistory[20];
    int historyIndex;
    
    // Curve Data Arrays (for visualization)
    float voltageHistory[CURVE_DATA_POINTS];
    float currentHistory[CURVE_DATA_POINTS];
    float powerHistory[CURVE_DATA_POINTS];
    float socHistory[CURVE_DATA_POINTS];
    unsigned long timeHistory[CURVE_DATA_POINTS];
    int curveDataIndex;
    
    // Discharge Curve Profile
    float dischargeCurveVoltage[DISCHARGE_CURVE_POINTS];
    float dischargeCurveSOC[DISCHARGE_CURVE_POINTS];
    int dischargeCurveIndex;
    bool isProfileActive;
    
    // Load Analysis
    float peakPower;
    float avgPower;
    float minVoltage;
    float maxVoltage;
    float loadFactor;
    float powerSamples[20];
    int powerSampleIndex;
    
    // Advanced Metrics
    float voltageDropRate;
    float dischargeRate;
    float efficiencyScore;
    float cycleCount;
    float depthOfDischarge;
    
    // Discharge Characteristics
    float lastFullVoltage;
    float dischargeStartAh;
    float dischargeEndAh;
    float measuredCapacity;
    
    // Health Indicators
    bool isWeak;
    bool isCritical;
    bool isCharging;
    bool isDischarging;
    float healthScore;
    float capacityFade;
    
    unsigned long lastUpdateTime;
    unsigned long lastHealthCheckTime;

public:
    BatteryHealthMonitor() {
        voltage = 0.0;
        current = 0.0;
        power = 0.0;
        cumulativeAh = 0.0;
        stateOfCharge = 100.0;
        stateOfHealth = 100.0;
        internalResistance = 0.0;
        temperature = 25.0;
        
        loadCurveIndex = 0;
        historyIndex = 0;
        
        lastFullVoltage = BATTERY_FULL_VOLTAGE;
        dischargeStartAh = 0.0;
        dischargeEndAh = 0.0;
        measuredCapacity = BATTERY_NOMINAL_CAPACITY;
        
        isWeak = false;
        isCritical = false;
        isCharging = false;
        isDischarging = false;
        healthScore = 100.0;
        capacityFade = 0.0;
        
        lastUpdateTime = 0;
        lastHealthCheckTime = 0;
        
        // Initialize arrays
        for (int i = 0; i < 10; i++) {
            voltageUnderLoad[i] = 0.0;
            currentUnderLoad[i] = 0.0;
        }
        for (int i = 0; i < 20; i++) {
            resistanceHistory[i] = 0.0;
            capacityHistory[i] = BATTERY_NOMINAL_CAPACITY;
        }
        
        // Initialize curve data arrays
        curveDataIndex = 0;
        dischargeCurveIndex = 0;
        isProfileActive = false;
        powerSampleIndex = 0;
        
        for (int i = 0; i < CURVE_DATA_POINTS; i++) {
            voltageHistory[i] = 0.0;
            currentHistory[i] = 0.0;
            powerHistory[i] = 0.0;
            socHistory[i] = 100.0;
            timeHistory[i] = 0;
        }
        
        for (int i = 0; i < DISCHARGE_CURVE_POINTS; i++) {
            dischargeCurveVoltage[i] = 0.0;
            dischargeCurveSOC[i] = 0.0;
        }
        
        for (int i = 0; i < 20; i++) {
            powerSamples[i] = 0.0;
        }
        
        // Initialize metrics
        peakPower = 0.0;
        avgPower = 0.0;
        minVoltage = BATTERY_FULL_VOLTAGE;
        maxVoltage = BATTERY_FULL_VOLTAGE;
        loadFactor = 0.0;
        voltageDropRate = 0.0;
        dischargeRate = 0.0;
        efficiencyScore = 100.0;
        cycleCount = 0.0;
        depthOfDischarge = 0.0;
    }
    
    void update(float v, float i) {
        unsigned long currentTime = millis();
        float deltaTime = (currentTime - lastUpdateTime) / 1000.0; // seconds
        
        voltage = v;
        current = i;
        power = v * i;
        
        // Coulomb Counting for SOC
        if (deltaTime > 0 && deltaTime < 10) { // Sanity check
            cumulativeAh += (current * deltaTime) / 3600.0; // Ah
            
            // Determine charge/discharge state
            if (current > 0.1) {
                isCharging = true;
                isDischarging = false;
            } else if (current < -0.1) {
                isCharging = false;
                isDischarging = true;
            } else {
                isCharging = false;
                isDischarging = false;
            }
        }
        
        // Update SOC using voltage-based estimation (complementary to coulomb counting)
        updateStateOfCharge();
        
        // Update load curve data
        updateLoadCurve(v, abs(i));
        
        // Update curve history for visualization
        updateCurveHistory(currentTime);
        
        // Update discharge profile if discharging
        if (isDischarging) {
            updateDischargeProfile();
        }
        
        // Update load analysis metrics
        updateLoadAnalysis();
        
        // Calculate internal resistance from load curve
        if ((currentTime - lastHealthCheckTime) > HEALTH_CHECK_INTERVAL) {
            performHealthCheck();
            lastHealthCheckTime = currentTime;
        }
        
        lastUpdateTime = currentTime;
    }
    
    void updateStateOfCharge() {
        // Voltage-based SOC estimation (more accurate when battery is at rest)
        float voltageSOC = 0.0;
        
        if (voltage >= BATTERY_FULL_VOLTAGE) {
            voltageSOC = 100.0;
        } else if (voltage <= BATTERY_EMPTY_VOLTAGE) {
            voltageSOC = 0.0;
        } else {
            // Linear approximation (can be improved with battery-specific discharge curve)
            voltageSOC = ((voltage - BATTERY_EMPTY_VOLTAGE) / 
                         (BATTERY_FULL_VOLTAGE - BATTERY_EMPTY_VOLTAGE)) * 100.0;
        }
        
        // Coulomb counting SOC
        float coulombSOC = (cumulativeAh / measuredCapacity) * 100.0;
        coulombSOC = constrain(coulombSOC, 0.0, 100.0);
        
        // Hybrid SOC: Blend both methods
        if (isCharging || isDischarging) {
            // Trust coulomb counting more during active charging/discharging
            stateOfCharge = 0.7 * coulombSOC + 0.3 * voltageSOC;
        } else {
            // Trust voltage more at rest
            stateOfCharge = 0.3 * coulombSOC + 0.7 * voltageSOC;
            // Recalibrate coulomb counter
            cumulativeAh = (stateOfCharge / 100.0) * measuredCapacity;
        }
        
        stateOfCharge = constrain(stateOfCharge, 0.0, 100.0);
    }
    
    void updateLoadCurve(float v, float i) {
        // Store load curve data for analysis
        if (i > 0.5) { // Only record significant load
            voltageUnderLoad[loadCurveIndex] = v;
            currentUnderLoad[loadCurveIndex] = i;
            loadCurveIndex = (loadCurveIndex + 1) % 10;
        }
    }
    
    void performHealthCheck() {
        // Calculate internal resistance from load curve
        calculateInternalResistance();
        
        // Estimate capacity fade
        estimateCapacityFade();
        
        // Calculate State of Health
        calculateStateOfHealth();
        
        // Update health flags
        updateHealthFlags();
        
        // Store in history
        resistanceHistory[historyIndex] = internalResistance;
        capacityHistory[historyIndex] = measuredCapacity;
        historyIndex = (historyIndex + 1) % 20;
    }
    
    void calculateInternalResistance() {
        // Use multiple load points to calculate resistance
        float sumR = 0.0;
        int validPoints = 0;
        
        // Find open circuit voltage (highest voltage in recent samples)
        float openCircuitVoltage = voltage;
        for (int i = 0; i < 10; i++) {
            if (voltageUnderLoad[i] > openCircuitVoltage) {
                openCircuitVoltage = voltageUnderLoad[i];
            }
        }
        
        // Calculate resistance from voltage drop under load
        for (int i = 0; i < 10; i++) {
            if (currentUnderLoad[i] > 0.5) { // Valid load point
                float voltageDrop = openCircuitVoltage - voltageUnderLoad[i];
                float resistance = voltageDrop / currentUnderLoad[i];
                
                if (resistance > 0 && resistance < 1.0) { // Sanity check
                    sumR += resistance;
                    validPoints++;
                }
            }
        }
        
        if (validPoints > 0) {
            internalResistance = sumR / validPoints;
        } else {
            // Fallback: simple calculation
            if (abs(current) > 0.5) {
                float restVoltage = BATTERY_FULL_VOLTAGE * (stateOfCharge / 100.0);
                internalResistance = abs((restVoltage - voltage) / current);
            }
        }
        
        // Limit to reasonable range
        internalResistance = constrain(internalResistance, 0.01, 2.0);
    }
    
    void estimateCapacityFade() {
        // Track full discharge cycles to measure actual capacity
        // This is simplified - real implementation would track complete cycles
        
        // Estimate capacity based on internal resistance increase
        // As battery ages, resistance increases and capacity decreases
        float resistanceRatio = internalResistance / MAX_INTERNAL_RESISTANCE;
        float estimatedCapacityPercent = 100.0 / (1.0 + (resistanceRatio - 1.0) * 2.0);
        estimatedCapacityPercent = constrain(estimatedCapacityPercent, 50.0, 100.0);
        
        measuredCapacity = BATTERY_NOMINAL_CAPACITY * (estimatedCapacityPercent / 100.0);
        capacityFade = 100.0 - estimatedCapacityPercent;
    }
    
    void calculateStateOfHealth() {
        // SOH based on multiple factors
        float capacityHealth = (measuredCapacity / BATTERY_NOMINAL_CAPACITY) * 100.0;
        
        float resistanceHealth = 100.0;
        if (internalResistance > MAX_INTERNAL_RESISTANCE) {
            resistanceHealth = MAX_INTERNAL_RESISTANCE / internalResistance * 100.0;
        }
        
        // Weighted average
        stateOfHealth = 0.6 * capacityHealth + 0.4 * resistanceHealth;
        stateOfHealth = constrain(stateOfHealth, 0.0, 100.0);
        
        // Calculate overall health score
        healthScore = stateOfHealth;
    }
    
    void updateHealthFlags() {
        isWeak = (internalResistance > MAX_INTERNAL_RESISTANCE) || (stateOfHealth < 70.0);
        isCritical = (internalResistance > CRITICAL_INTERNAL_RESISTANCE) || (stateOfHealth < 50.0);
    }
    
    void updateCurveHistory(unsigned long currentTime) {
        // Store historical data for curve plotting
        voltageHistory[curveDataIndex] = voltage;
        currentHistory[curveDataIndex] = current;
        powerHistory[curveDataIndex] = power;
        socHistory[curveDataIndex] = stateOfCharge;
        timeHistory[curveDataIndex] = currentTime;
        
        curveDataIndex = (curveDataIndex + 1) % CURVE_DATA_POINTS;
        
        // Calculate voltage drop rate
        int prevIndex = (curveDataIndex - 2 + CURVE_DATA_POINTS) % CURVE_DATA_POINTS;
        if (timeHistory[curveDataIndex - 1] > 0 && isDischarging) {
            float timeDiff = (currentTime - timeHistory[prevIndex]) / 1000.0; // seconds
            if (timeDiff > 0) {
                voltageDropRate = (voltageHistory[prevIndex] - voltage) / timeDiff; // V/s
            }
        }
    }
    
    void updateDischargeProfile() {
        // Build discharge curve for battery characterization
        // Store voltage vs SOC relationship
        if (dischargeCurveIndex < DISCHARGE_CURVE_POINTS) {
            // Only store if there's significant change
            float lastSOC = dischargeCurveIndex > 0 ? 
                           dischargeCurveSOC[dischargeCurveIndex - 1] : 100.0;
            
            if (abs(lastSOC - stateOfCharge) > 2.0) { // 2% change
                dischargeCurveSOC[dischargeCurveIndex] = stateOfCharge;
                dischargeCurveVoltage[dischargeCurveIndex] = voltage;
                dischargeCurveIndex++;
            }
        }
        
        // Calculate discharge rate (Ah/hour)
        if (abs(current) > 0.1) {
            dischargeRate = abs(current); // Simplified: A = Ah/h for 1 hour
        }
    }
    
    void updateLoadAnalysis() {
        // Track power metrics
        powerSamples[powerSampleIndex] = power;
        powerSampleIndex = (powerSampleIndex + 1) % 20;
        
        // Update peak power
        if (power > peakPower) {
            peakPower = power;
        }
        
        // Calculate average power
        float sumPower = 0.0;
        for (int i = 0; i < 20; i++) {
            sumPower += powerSamples[i];
        }
        avgPower = sumPower / 20.0;
        
        // Calculate load factor
        if (peakPower > 0) {
            loadFactor = (avgPower / peakPower) * 100.0;
        }
        
        // Track voltage range
        if (voltage < minVoltage) minVoltage = voltage;
        if (voltage > maxVoltage) maxVoltage = voltage;
        
        // Calculate depth of discharge
        depthOfDischarge = 100.0 - stateOfCharge;
        
        // Estimate cycle count (simplified)
        if (stateOfCharge < 20.0 && !isCharging) {
            // Deep discharge detected
            cycleCount += 0.001; // Increment gradually
        }
        
        // Calculate efficiency score
        efficiencyScore = 100.0 - (capacityFade * 0.5) - (depthOfDischarge * 0.2);
        efficiencyScore = constrain(efficiencyScore, 0.0, 100.0);
    }
    
    // Getters
    float getVoltage() { return voltage; }
    float getCurrent() { return current; }
    float getPower() { return power; }
    float getSOC() { return stateOfCharge; }
    float getSOH() { return stateOfHealth; }
    float getInternalResistance() { return internalResistance; }
    float getHealthScore() { return healthScore; }
    float getCapacityFade() { return capacityFade; }
    float getMeasuredCapacity() { return measuredCapacity; }
    bool getIsWeak() { return isWeak; }
    bool getIsCritical() { return isCritical; }
    bool getIsCharging() { return isCharging; }
    bool getIsDischarging() { return isDischarging; }
    
    String getHealthStatus() {
        if (isCritical) return "Critical - Replace Soon";
        if (isWeak) return "Weak - Monitor Closely";
        if (stateOfHealth > 90) return "Excellent";
        if (stateOfHealth > 80) return "Good";
        return "Fair";
    }
    
    String getChargeStatus() {
        if (isCharging) return "Charging";
        if (isDischarging) return "Discharging";
        return "Idle";
    }
    
    // Advanced metrics getters
    float getPeakPower() { return peakPower; }
    float getAvgPower() { return avgPower; }
    float getLoadFactor() { return loadFactor; }
    float getMinVoltage() { return minVoltage; }
    float getMaxVoltage() { return maxVoltage; }
    float getVoltageDropRate() { return voltageDropRate * 1000.0; } // mV/s
    float getDischargeRate() { return dischargeRate; }
    float getEfficiencyScore() { return efficiencyScore; }
    float getCycleCount() { return cycleCount; }
    float getDepthOfDischarge() { return depthOfDischarge; }
    
    // Get curve data for charting
    String getVoltageHistoryJSON() {
        String json = "[";
        for (int i = 0; i < CURVE_DATA_POINTS; i++) {
            if (i > 0) json += ",";
            json += String(voltageHistory[i], 2);
        }
        json += "]";
        return json;
    }
    
    String getCurrentHistoryJSON() {
        String json = "[";
        for (int i = 0; i < CURVE_DATA_POINTS; i++) {
            if (i > 0) json += ",";
            json += String(currentHistory[i], 2);
        }
        json += "]";
        return json;
    }
    
    String getPowerHistoryJSON() {
        String json = "[";
        for (int i = 0; i < CURVE_DATA_POINTS; i++) {
            if (i > 0) json += ",";
            json += String(powerHistory[i], 2);
        }
        json += "]";
        return json;
    }
    
    String getSOCHistoryJSON() {
        String json = "[";
        for (int i = 0; i < CURVE_DATA_POINTS; i++) {
            if (i > 0) json += ",";
            json += String(socHistory[i], 1);
        }
        json += "]";
        return json;
    }
    
    String getDischargeCurveJSON() {
        String json = "{\"soc\":[";
        for (int i = 0; i < dischargeCurveIndex && i < DISCHARGE_CURVE_POINTS; i++) {
            if (i > 0) json += ",";
            json += String(dischargeCurveSOC[i], 1);
        }
        json += "],\"voltage\":[";
        for (int i = 0; i < dischargeCurveIndex && i < DISCHARGE_CURVE_POINTS; i++) {
            if (i > 0) json += ",";
            json += String(dischargeCurveVoltage[i], 2);
        }
        json += "]}";
        return json;
    }
};

// ==================== GLOBAL VARIABLES ====================
BatteryHealthMonitor batteryMonitor;

// AC Power Monitoring
float acVoltage = 0.0;
float acCurrent = 0.0;
float acPower = 0.0;
float acEnergy = 0.0;
float acFrequency = 0.0;
float acPowerFactor = 0.0;

// AC Power Analysis
float acVoltageHistory[CURVE_DATA_POINTS];
float acCurrentHistory[CURVE_DATA_POINTS];
float acPowerHistory[CURVE_DATA_POINTS];
float acPowerFactorHistory[CURVE_DATA_POINTS];
int acCurveIndex = 0;
float acPeakPower = 0.0;
float acAvgPower = 0.0;
float acTotalEnergy = 0.0;

// System State
bool relayState = false;
bool acAvailable = false;
unsigned long lastSampleTime = 0;

// Simulation Mode (for demo when sensors not connected)
bool simulationMode = true;  // Set to false when real sensors are connected
float simBatterySOC = 85.0;
float simBatteryVoltage = 12.5;
float simBatteryCurrent = -5.5;
float simACMode = true;  // true = AC available, false = inverter mode
unsigned long simModeChangeTime = 0;
float simLoadVariation = 0.0;

// ==================== SIMULATION FUNCTIONS ====================
void generateSimulatedData() {
    unsigned long currentTime = millis();
    
    // Switch between AC and inverter mode every 2 minutes for demo
    if (currentTime - simModeChangeTime > 120000) {
        simACMode = !simACMode;
        simModeChangeTime = currentTime;
    }
    
    // Add natural variations
    float timeVariation = sin(currentTime / 5000.0) * 0.1;
    float randomNoise = (random(-100, 100) / 1000.0);
    simLoadVariation = sin(currentTime / 10000.0) * 0.3 + randomNoise;
    
    // Simulate AC Power
    if (simACMode) {
        // Normal AC mode - stable 231V
        acAvailable = true;
        acVoltage = 231.0 + (sin(currentTime / 3000.0) * 2.0) + randomNoise * 5.0;  // 227-235V
        acCurrent = 2.5 + simLoadVariation + randomNoise * 0.5;  // 2-3A varying load
        acCurrent = constrain(acCurrent, 0.5, 5.0);
        acPower = acVoltage * acCurrent;
        acFrequency = 50.0 + randomNoise * 0.2;  // 49.8-50.2 Hz
        acPowerFactor = 0.95 + randomNoise * 0.03;  // 0.92-0.98
        acPowerFactor = constrain(acPowerFactor, 0.85, 1.0);
        
        // Battery charging when AC is available
        simBatteryCurrent = 3.5 + timeVariation;  // Charging current
        simBatterySOC += 0.01;  // Slowly charging
        if (simBatterySOC > 100.0) simBatterySOC = 100.0;
        
    } else {
        // Inverter mode - lower voltage ~188.5V
        acAvailable = false;
        acVoltage = 188.5 + (sin(currentTime / 2000.0) * 3.5) + randomNoise * 4.0;  // 182-195V
        acCurrent = 3.8 + simLoadVariation * 1.5 + randomNoise * 0.8;  // Higher current in inverter mode
        acCurrent = constrain(acCurrent, 2.0, 8.0);
        acPower = acVoltage * acCurrent;
        acFrequency = 49.5 + randomNoise * 0.5;  // Slightly less stable
        acPowerFactor = 0.88 + randomNoise * 0.05;  // Lower power factor
        acPowerFactor = constrain(acPowerFactor, 0.80, 0.95);
        
        // Battery discharging when on inverter
        simBatteryCurrent = -(4.5 + simLoadVariation * 2.0);  // Negative = discharging
        simBatterySOC -= 0.008;  // Slowly discharging
        if (simBatterySOC < 15.0) {
            simACMode = true;  // Switch back to AC to prevent deep discharge
            simBatterySOC = 15.0;
        }
    }
    
    // Simulate battery voltage based on SOC
    // Lead-acid discharge curve approximation
    if (simBatterySOC > 90) {
        simBatteryVoltage = 13.2 + (simBatterySOC - 90) * 0.06;  // 13.2-13.8V
    } else if (simBatterySOC > 50) {
        simBatteryVoltage = 12.4 + (simBatterySOC - 50) * 0.02;  // 12.4-13.2V
    } else if (simBatterySOC > 20) {
        simBatteryVoltage = 11.8 + (simBatterySOC - 20) * 0.02;  // 11.8-12.4V
    } else {
        simBatteryVoltage = 10.8 + (simBatterySOC - 0) * 0.05;  // 10.8-11.8V
    }
    
    // Add voltage drop under load when discharging
    if (simBatteryCurrent < 0) {
        float voltageDrop = abs(simBatteryCurrent) * 0.08;  // Internal resistance drop
        simBatteryVoltage -= voltageDrop;
    }
    
    // Add small variations
    simBatteryVoltage += randomNoise * 0.05;
    simBatteryCurrent += randomNoise * 0.1;
    
    // Constrain values
    simBatteryVoltage = constrain(simBatteryVoltage, 10.5, 14.5);
    simBatterySOC = constrain(simBatterySOC, 0.0, 100.0);
    
    // Update AC energy (cumulative)
    acEnergy += (acPower / 1000.0) * (SAMPLE_INTERVAL / 3600000.0);  // kWh
}

// ==================== SETUP ====================
void setup() {
    Serial.begin(115200);
    Serial.println("\n\n=== Smart IPS Monitor v2.0 ===");
    
    // Initialize Hardware
    initializeHardware();
    
    // Connect to WiFi
    connectToWiFi();
    
    // Initialize Web Server
    setupWebServer();
    
    Serial.println("System ready!");
    
    if (simulationMode) {
        Serial.println("\n*** SIMULATION MODE ACTIVE ***");
        Serial.println("Generating realistic demo data");
        Serial.println("Set simulationMode = false for real sensors\n");
    }
}

void initializeHardware() {
    // Initialize Relay
    pinMode(RELAY_PIN, OUTPUT);
    digitalWrite(RELAY_PIN, LOW);
    
    // Initialize INA219 (DC Battery Monitor)
    if (!ina219.begin()) {
        Serial.println("Failed to find INA219 chip");
    } else {
        ina219.setCalibration_16V_400mA(); // Adjust based on your setup
        Serial.println("INA219 initialized");
    }
    
    // Initialize PZEM004T (AC Monitor)
    Serial2.begin(9600, SERIAL_8N1, 16, 17);
    Serial.println("PZEM-004T initialized");
    
    // Initialize SPIFFS
    if (!SPIFFS.begin(true)) {
        Serial.println("SPIFFS mount failed");
    } else {
        Serial.println("SPIFFS mounted");
    }
}

void connectToWiFi() {
    Serial.print("Connecting to WiFi");
    WiFi.begin(ssid, password);
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWiFi Connected!");
        Serial.print("IP Address: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\nWiFi Connection Failed!");
    }
}

void setupWebServer() {
    // Main dashboard
    server.on("/", HTTP_GET, handleRoot);
    
    // API endpoint for real-time data
    server.on("/api/data", HTTP_GET, handleAPIData);
    
    // Control endpoints
    server.on("/api/relay", HTTP_POST, handleRelayControl);
    
    // Curve data endpoint
    server.on("/api/curves", HTTP_GET, handleCurveData);
    
    // Serve static files
    server.serveStatic("/", SPIFFS, "/");
    
    server.begin();
    Serial.println("Web server started");
}
    Serial.println("Connected! IP Address: ");
    Serial.println(WiFi.localIP());

// ==================== WEB HANDLERS ====================
void handleRoot(AsyncWebServerRequest *request) {
    String html = generateDashboardHTML();
    request->send(200, "text/html", html);
}

void handleAPIData(AsyncWebServerRequest *request) {
    StaticJsonDocument<1024> doc;
    
    // AC Power Data
    doc["ac"]["voltage"] = acVoltage;
    doc["ac"]["current"] = acCurrent;
    doc["ac"]["power"] = acPower;
    doc["ac"]["energy"] = acEnergy;
    doc["ac"]["frequency"] = acFrequency;
    doc["ac"]["powerFactor"] = acPowerFactor;
    doc["ac"]["available"] = acAvailable;
    
    // Battery Data
    doc["battery"]["voltage"] = batteryMonitor.getVoltage();
    doc["battery"]["current"] = batteryMonitor.getCurrent();
    doc["battery"]["power"] = batteryMonitor.getPower();
    doc["battery"]["soc"] = batteryMonitor.getSOC();
    doc["battery"]["soh"] = batteryMonitor.getSOH();
    doc["battery"]["internalResistance"] = batteryMonitor.getInternalResistance();
    doc["battery"]["healthScore"] = batteryMonitor.getHealthScore();
    doc["battery"]["capacityFade"] = batteryMonitor.getCapacityFade();
    doc["battery"]["measuredCapacity"] = batteryMonitor.getMeasuredCapacity();
    doc["battery"]["healthStatus"] = batteryMonitor.getHealthStatus();
    doc["battery"]["chargeStatus"] = batteryMonitor.getChargeStatus();
    doc["battery"]["isWeak"] = batteryMonitor.getIsWeak();
    doc["battery"]["isCritical"] = batteryMonitor.getIsCritical();
    
    // Advanced Battery Metrics
    doc["battery"]["peakPower"] = batteryMonitor.getPeakPower();
    doc["battery"]["avgPower"] = batteryMonitor.getAvgPower();
    doc["battery"]["loadFactor"] = batteryMonitor.getLoadFactor();
    doc["battery"]["minVoltage"] = batteryMonitor.getMinVoltage();
    doc["battery"]["maxVoltage"] = batteryMonitor.getMaxVoltage();
    doc["battery"]["voltageDropRate"] = batteryMonitor.getVoltageDropRate();
    doc["battery"]["dischargeRate"] = batteryMonitor.getDischargeRate();
    doc["battery"]["efficiencyScore"] = batteryMonitor.getEfficiencyScore();
    doc["battery"]["cycleCount"] = batteryMonitor.getCycleCount();
    doc["battery"]["depthOfDischarge"] = batteryMonitor.getDepthOfDischarge();
    
    // System Data
    doc["system"]["relayState"] = relayState;
    doc["system"]["uptime"] = millis() / 1000;
    doc["system"]["wifiRSSI"] = WiFi.RSSI();
    
    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void handleRelayControl(AsyncWebServerRequest *request) {
    if (request->hasParam("state", true)) {
        String state = request->getParam("state", true)->value();
        relayState = (state == "on");
        digitalWrite(RELAY_PIN, relayState ? HIGH : LOW);
        request->send(200, "text/plain", relayState ? "ON" : "OFF");
    } else {
        request->send(400, "text/plain", "Missing state parameter");
    }
}

void handleCurveData(AsyncWebServerRequest *request) {
    String json = "{";
    
    // Battery curves
    json += "\"battery\":{";
    json += "\"voltage\":" + batteryMonitor.getVoltageHistoryJSON() + ",";
    json += "\"current\":" + batteryMonitor.getCurrentHistoryJSON() + ",";
    json += "\"power\":" + batteryMonitor.getPowerHistoryJSON() + ",";
    json += "\"soc\":" + batteryMonitor.getSOCHistoryJSON() + ",";
    json += "\"dischargeCurve\":" + batteryMonitor.getDischargeCurveJSON();
    json += "},";
    
    // AC curves
    json += "\"ac\":{";
    json += "\"voltage\":[";
    for (int i = 0; i < CURVE_DATA_POINTS; i++) {
        if (i > 0) json += ",";
        json += String(acVoltageHistory[i], 1);
    }
    json += "],\"current\":[";
    for (int i = 0; i < CURVE_DATA_POINTS; i++) {
        if (i > 0) json += ",";
        json += String(acCurrentHistory[i], 2);
    }
    json += "],\"power\":[";
    for (int i = 0; i < CURVE_DATA_POINTS; i++) {
        if (i > 0) json += ",";
        json += String(acPowerHistory[i], 1);
    }
    json += "],\"powerFactor\":[";
    for (int i = 0; i < CURVE_DATA_POINTS; i++) {
        if (i > 0) json += ",";
        json += String(acPowerFactorHistory[i], 2);
    }
    json += "]}";
    json += "}";
    
    request->send(200, "application/json", json);
}

String generateDashboardHTML() {
    String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Smart IPS Dashboard</title>
    <script src="https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.js"></script>
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body {
            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            padding: 20px;
            min-height: 100vh;
        }
        .container {
            max-width: 1400px;
            margin: 0 auto;
        }
        h1 {
            color: white;
            text-align: center;
            margin-bottom: 30px;
            font-size: 2.5em;
            text-shadow: 2px 2px 4px rgba(0,0,0,0.3);
        }
        .grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(300px, 1fr));
            gap: 20px;
            margin-bottom: 20px;
        }
        .card {
            background: white;
            border-radius: 15px;
            padding: 25px;
            box-shadow: 0 10px 30px rgba(0,0,0,0.3);
            transition: transform 0.3s;
        }
        .card:hover {
            transform: translateY(-5px);
        }
        .card-title {
            font-size: 1.4em;
            color: #333;
            margin-bottom: 20px;
            padding-bottom: 10px;
            border-bottom: 3px solid #667eea;
        }
        .metric {
            display: flex;
            justify-content: space-between;
            padding: 12px 0;
            border-bottom: 1px solid #eee;
        }
        .metric:last-child {
            border-bottom: none;
        }
        .metric-label {
            color: #666;
            font-weight: 500;
        }
        .metric-value {
            color: #333;
            font-weight: bold;
            font-size: 1.1em;
        }
        .status-good { color: #10b981; }
        .status-warning { color: #f59e0b; }
        .status-critical { color: #ef4444; }
        .progress-bar {
            width: 100%;
            height: 25px;
            background: #e5e7eb;
            border-radius: 12px;
            overflow: hidden;
            margin: 10px 0;
        }
        .progress-fill {
            height: 100%;
            background: linear-gradient(90deg, #10b981, #34d399);
            transition: width 0.5s;
            display: flex;
            align-items: center;
            justify-content: center;
            color: white;
            font-weight: bold;
            font-size: 0.9em;
        }
        .toggle-btn {
            width: 100%;
            padding: 15px;
            font-size: 1.1em;
            border: none;
            border-radius: 10px;
            cursor: pointer;
            transition: all 0.3s;
            font-weight: bold;
        }
        .toggle-btn.on {
            background: #10b981;
            color: white;
        }
        .toggle-btn.off {
            background: #ef4444;
            color: white;
        }
        .toggle-btn:hover {
            opacity: 0.9;
            transform: scale(1.02);
        }
        .health-badge {
            display: inline-block;
            padding: 8px 16px;
            border-radius: 20px;
            font-weight: bold;
            font-size: 0.9em;
        }
        .badge-excellent { background: #d1fae5; color: #065f46; }
        .badge-good { background: #dbeafe; color: #1e40af; }
        .badge-fair { background: #fef3c7; color: #92400e; }
        .badge-weak { background: #fed7aa; color: #9a3412; }
        .badge-critical { background: #fee2e2; color: #991b1b; }
        @keyframes pulse {
            0%, 100% { opacity: 1; }
            50% { opacity: 0.5; }
        }
        .charging {
            animation: pulse 2s infinite;
        }
        .chart-container {
            position: relative;
            height: 250px;
            margin: 15px 0;
        }
        .wide-card {
            grid-column: span 2;
        }
        @media (max-width: 968px) {
            .wide-card {
                grid-column: span 1;
            }
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>⚡ Smart IPS Monitor</h1>
        <div style="text-align: center; color: white; margin-bottom: 20px; font-size: 1.1em;">
            <span id="systemMode" style="background: rgba(255,255,255,0.2); padding: 10px 20px; border-radius: 25px;">
                🔄 Live Monitoring
            </span>
        </div>
        
        <div class="grid">
            <!-- AC Power Card -->
            <div class="card">
                <div class="card-title">🔌 AC Power</div>
                <div class="metric">
                    <span class="metric-label">Voltage:</span>
                    <span class="metric-value" id="acVoltage">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Current:</span>
                    <span class="metric-value" id="acCurrent">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Power:</span>
                    <span class="metric-value" id="acPower">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Frequency:</span>
                    <span class="metric-value" id="acFrequency">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Power Factor:</span>
                    <span class="metric-value" id="acPowerFactor">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Status:</span>
                    <span class="metric-value" id="acStatus">--</span>
                </div>
            </div>
            
            <!-- Battery Status Card -->
            <div class="card">
                <div class="card-title">🔋 Battery Status</div>
                <div class="metric">
                    <span class="metric-label">Voltage:</span>
                    <span class="metric-value" id="batteryVoltage">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Current:</span>
                    <span class="metric-value" id="batteryCurrent">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Power:</span>
                    <span class="metric-value" id="batteryPower">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Status:</span>
                    <span class="metric-value" id="chargeStatus">--</span>
                </div>
                <div style="margin-top: 15px;">
                    <div style="color: #666; margin-bottom: 5px;">State of Charge (SOC)</div>
                    <div class="progress-bar">
                        <div class="progress-fill" id="socBar">0%</div>
                    </div>
                </div>
            </div>
            
            <!-- Battery Health Card -->
            <div class="card">
                <div class="card-title">💊 Battery Health</div>
                <div class="metric">
                    <span class="metric-label">Health Status:</span>
                    <span class="metric-value" id="healthStatus">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">State of Health:</span>
                    <span class="metric-value" id="soh">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Health Score:</span>
                    <span class="metric-value" id="healthScore">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Internal Resistance:</span>
                    <span class="metric-value" id="internalResistance">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Capacity Fade:</span>
                    <span class="metric-value" id="capacityFade">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Measured Capacity:</span>
                    <span class="metric-value" id="measuredCapacity">--</span>
                </div>
            </div>
            
            <!-- System Control Card -->
            <div class="card">
                <div class="card-title">⚙️ System Control</div>
                <div class="metric">
                    <span class="metric-label">Relay Status:</span>
                    <span class="metric-value" id="relayStatus">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Uptime:</span>
                    <span class="metric-value" id="uptime">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">WiFi Signal:</span>
                    <span class="metric-value" id="wifiSignal">--</span>
                </div>
                <div style="margin-top: 20px;">
                    <button class="toggle-btn off" id="relayBtn" onclick="toggleRelay()">
                        Turn ON
                    </button>
                </div>
            </div>
            
            <!-- Advanced Battery Analytics -->
            <div class="card">
                <div class="card-title">📊 Load Analytics</div>
                <div class="metric">
                    <span class="metric-label">Peak Power:</span>
                    <span class="metric-value" id="peakPower">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Avg Power:</span>
                    <span class="metric-value" id="avgPower">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Load Factor:</span>
                    <span class="metric-value" id="loadFactor">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Voltage Range:</span>
                    <span class="metric-value" id="voltageRange">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Discharge Rate:</span>
                    <span class="metric-value" id="dischargeRate">--</span>
                </div>
                <div class="metric">
                    <span class="metric-label">Cycle Count:</span>
                    <span class="metric-value" id="cycleCount">--</span>
                </div>
            </div>
        </div>
        
        <!-- Charts Section -->
        <div class="grid">
            <div class="card wide-card">
                <div class="card-title">📈 Battery Voltage & Current Curves</div>
                <div class="chart-container">
                    <canvas id="batteryChart"></canvas>
                </div>
            </div>
            
            <div class="card wide-card">
                <div class="card-title">⚡ Power & SOC Trend</div>
                <div class="chart-container">
                    <canvas id="powerChart"></canvas>
                </div>
            </div>
            
            <div class="card wide-card">
                <div class="card-title">🔌 AC Power Analysis</div>
                <div class="chart-container">
                    <canvas id="acChart"></canvas>
                </div>
            </div>
            
            <div class="card wide-card">
                <div class="card-title">📉 Discharge Curve Profile</div>
                <div class="chart-container">
                    <canvas id="dischargeChart"></canvas>
                </div>
            </div>
        </div>
    </div>
    
    <script>
        function updateData() {
            fetch('/api/data')
                .then(response => response.json())
                .then(data => {
                    // AC Power
                    document.getElementById('acVoltage').textContent = data.ac.voltage.toFixed(1) + ' V';
                    document.getElementById('acCurrent').textContent = data.ac.current.toFixed(2) + ' A';
                    document.getElementById('acPower').textContent = data.ac.power.toFixed(1) + ' W';
                    document.getElementById('acFrequency').textContent = data.ac.frequency.toFixed(1) + ' Hz';
                    document.getElementById('acPowerFactor').textContent = data.ac.powerFactor.toFixed(2);
                    
                    const acStatus = document.getElementById('acStatus');
                    const systemMode = document.getElementById('systemMode');
                    
                    if (data.ac.available) {
                        acStatus.textContent = 'Available';
                        acStatus.className = 'metric-value status-good';
                        systemMode.textContent = '🔌 AC Power Mode (Grid Online)';
                        systemMode.style.background = 'rgba(16, 185, 129, 0.3)';
                    } else {
                        acStatus.textContent = 'Unavailable';
                        acStatus.className = 'metric-value status-critical';
                        systemMode.textContent = '🔋 Inverter Mode (Battery Backup)';
                        systemMode.style.background = 'rgba(245, 158, 11, 0.3)';
                    }
                    
                    // Battery Status
                    document.getElementById('batteryVoltage').textContent = data.battery.voltage.toFixed(2) + ' V';
                    document.getElementById('batteryCurrent').textContent = data.battery.current.toFixed(2) + ' A';
                    document.getElementById('batteryPower').textContent = data.battery.power.toFixed(2) + ' W';
                    document.getElementById('chargeStatus').textContent = data.battery.chargeStatus;
                    
                    // SOC Progress Bar
                    const soc = data.battery.soc;
                    const socBar = document.getElementById('socBar');
                    socBar.style.width = soc + '%';
                    socBar.textContent = soc.toFixed(1) + '%';
                    
                    if (soc > 70) {
                        socBar.style.background = 'linear-gradient(90deg, #10b981, #34d399)';
                    } else if (soc > 30) {
                        socBar.style.background = 'linear-gradient(90deg, #f59e0b, #fbbf24)';
                    } else {
                        socBar.style.background = 'linear-gradient(90deg, #ef4444, #f87171)';
                    }
                    
                    if (data.battery.chargeStatus === 'Charging') {
                        socBar.classList.add('charging');
                    } else {
                        socBar.classList.remove('charging');
                    }
                    
                    // Battery Health
                    const healthStatus = document.getElementById('healthStatus');
                    healthStatus.textContent = data.battery.healthStatus;
                    healthStatus.className = 'metric-value health-badge ';
                    
                    if (data.battery.isCritical) {
                        healthStatus.className += 'badge-critical';
                    } else if (data.battery.isWeak) {
                        healthStatus.className += 'badge-weak';
                    } else if (data.battery.soh > 90) {
                        healthStatus.className += 'badge-excellent';
                    } else if (data.battery.soh > 80) {
                        healthStatus.className += 'badge-good';
                    } else {
                        healthStatus.className += 'badge-fair';
                    }
                    
                    document.getElementById('soh').textContent = data.battery.soh.toFixed(1) + '%';
                    document.getElementById('healthScore').textContent = data.battery.healthScore.toFixed(1) + '/100';
                    document.getElementById('internalResistance').textContent = 
                        (data.battery.internalResistance * 1000).toFixed(1) + ' mΩ';
                    document.getElementById('capacityFade').textContent = data.battery.capacityFade.toFixed(1) + '%';
                    document.getElementById('measuredCapacity').textContent = 
                        data.battery.measuredCapacity.toFixed(1) + ' Ah';
                    
                    // Advanced Analytics
                    document.getElementById('peakPower').textContent = data.battery.peakPower.toFixed(1) + ' W';
                    document.getElementById('avgPower').textContent = data.battery.avgPower.toFixed(1) + ' W';
                    document.getElementById('loadFactor').textContent = data.battery.loadFactor.toFixed(1) + '%';
                    document.getElementById('voltageRange').textContent = 
                        data.battery.minVoltage.toFixed(2) + ' - ' + data.battery.maxVoltage.toFixed(2) + ' V';
                    document.getElementById('dischargeRate').textContent = data.battery.dischargeRate.toFixed(2) + ' A';
                    document.getElementById('cycleCount').textContent = data.battery.cycleCount.toFixed(1);
                    
                    // System
                    const relayBtn = document.getElementById('relayBtn');
                    const relayStatus = document.getElementById('relayStatus');
                    if (data.system.relayState) {
                        relayBtn.className = 'toggle-btn on';
                        relayBtn.textContent = 'Turn OFF';
                        relayStatus.textContent = 'ON';
                        relayStatus.className = 'metric-value status-good';
                    } else {
                        relayBtn.className = 'toggle-btn off';
                        relayBtn.textContent = 'Turn ON';
                        relayStatus.textContent = 'OFF';
                        relayStatus.className = 'metric-value';
                    }
                    
                    const uptimeSeconds = data.system.uptime;
                    const hours = Math.floor(uptimeSeconds / 3600);
                    const minutes = Math.floor((uptimeSeconds % 3600) / 60);
                    document.getElementById('uptime').textContent = hours + 'h ' + minutes + 'm';
                    
                    const rssi = data.system.wifiRSSI;
                    document.getElementById('wifiSignal').textContent = rssi + ' dBm';
                })
                .catch(error => console.error('Error:', error));
        }
        
        function toggleRelay() {
            const relayBtn = document.getElementById('relayBtn');
            const newState = relayBtn.classList.contains('off') ? 'on' : 'off';
            
            fetch('/api/relay', {
                method: 'POST',
                headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
                body: 'state=' + newState
            })
            .then(() => updateData())
            .catch(error => console.error('Error:', error));
        }
        
        // Chart instances
        let batteryChart, powerChart, acChart, dischargeChart;
        
        function initCharts() {
            const chartConfig = {
                type: 'line',
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    animation: { duration: 300 },
                    scales: {
                        x: { display: false },
                        y: { beginAtZero: false }
                    },
                    plugins: {
                        legend: { display: true, position: 'top' }
                    }
                }
            };
            
            // Battery Voltage & Current Chart
            batteryChart = new Chart(document.getElementById('batteryChart'), {
                ...chartConfig,
                data: {
                    labels: Array(60).fill(''),
                    datasets: [{
                        label: 'Voltage (V)',
                        data: [],
                        borderColor: 'rgb(59, 130, 246)',
                        tension: 0.4,
                        yAxisID: 'y'
                    }, {
                        label: 'Current (A)',
                        data: [],
                        borderColor: 'rgb(239, 68, 68)',
                        tension: 0.4,
                        yAxisID: 'y1'
                    }]
                },
                options: {
                    ...chartConfig.options,
                    scales: {
                        y: { type: 'linear', display: true, position: 'left' },
                        y1: { type: 'linear', display: true, position: 'right', grid: { drawOnChartArea: false } }
                    }
                }
            });
            
            // Power & SOC Chart
            powerChart = new Chart(document.getElementById('powerChart'), {
                ...chartConfig,
                data: {
                    labels: Array(60).fill(''),
                    datasets: [{
                        label: 'Power (W)',
                        data: [],
                        borderColor: 'rgb(16, 185, 129)',
                        tension: 0.4,
                        yAxisID: 'y'
                    }, {
                        label: 'SOC (%)',
                        data: [],
                        borderColor: 'rgb(245, 158, 11)',
                        tension: 0.4,
                        yAxisID: 'y1'
                    }]
                },
                options: {
                    ...chartConfig.options,
                    scales: {
                        y: { type: 'linear', display: true, position: 'left' },
                        y1: { type: 'linear', display: true, position: 'right', min: 0, max: 100, grid: { drawOnChartArea: false } }
                    }
                }
            });
            
            // AC Power Analysis Chart
            acChart = new Chart(document.getElementById('acChart'), {
                ...chartConfig,
                data: {
                    labels: Array(60).fill(''),
                    datasets: [{
                        label: 'AC Power (W)',
                        data: [],
                        borderColor: 'rgb(139, 92, 246)',
                        tension: 0.4,
                        yAxisID: 'y'
                    }, {
                        label: 'Power Factor',
                        data: [],
                        borderColor: 'rgb(236, 72, 153)',
                        tension: 0.4,
                        yAxisID: 'y1'
                    }]
                },
                options: {
                    ...chartConfig.options,
                    scales: {
                        y: { type: 'linear', display: true, position: 'left' },
                        y1: { type: 'linear', display: true, position: 'right', min: 0, max: 1, grid: { drawOnChartArea: false } }
                    }
                }
            });
            
            // Discharge Curve Chart
            dischargeChart = new Chart(document.getElementById('dischargeChart'), {
                type: 'scatter',
                data: {
                    datasets: [{
                        label: 'Discharge Profile',
                        data: [],
                        borderColor: 'rgb(99, 102, 241)',
                        backgroundColor: 'rgba(99, 102, 241, 0.5)',
                        showLine: true,
                        tension: 0.4
                    }]
                },
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    scales: {
                        x: { title: { display: true, text: 'State of Charge (%)' }, min: 0, max: 100 },
                        y: { title: { display: true, text: 'Voltage (V)' } }
                    },
                    plugins: {
                        legend: { display: true }
                    }
                }
            });
        }
        
        function updateCharts() {
            fetch('/api/curves')
                .then(response => response.json())
                .then(data => {
                    // Update Battery Chart
                    batteryChart.data.datasets[0].data = data.battery.voltage;
                    batteryChart.data.datasets[1].data = data.battery.current;
                    batteryChart.update('none');
                    
                    // Update Power Chart
                    powerChart.data.datasets[0].data = data.battery.power;
                    powerChart.data.datasets[1].data = data.battery.soc;
                    powerChart.update('none');
                    
                    // Update AC Chart
                    acChart.data.datasets[0].data = data.ac.power;
                    acChart.data.datasets[1].data = data.ac.powerFactor;
                    acChart.update('none');
                    
                    // Update Discharge Curve
                    if (data.battery.dischargeCurve.soc.length > 0) {
                        const dischargeData = [];
                        for (let i = 0; i < data.battery.dischargeCurve.soc.length; i++) {
                            dischargeData.push({
                                x: data.battery.dischargeCurve.soc[i],
                                y: data.battery.dischargeCurve.voltage[i]
                            });
                        }
                        dischargeChart.data.datasets[0].data = dischargeData;
                        dischargeChart.update('none');
                    }
                })
                .catch(error => console.error('Curve Error:', error));
        }
        
        // Initialize charts on load
        initCharts();
        
        // Update every 2 seconds
        updateData();
        setInterval(updateData, 2000);
        
        // Update charts every 3 seconds
        updateCharts();
        setInterval(updateCharts, 3000);
    </script>
</body>
</html>
)rawliteral";
    return html;
}

// ==================== MAIN LOOP ====================
void loop() {
    unsigned long currentTime = millis();
    
    // Sample data at defined interval
    if (currentTime - lastSampleTime >= SAMPLE_INTERVAL) {
        
        if (simulationMode) {
            // Use simulated data for demo
            generateSimulatedData();
        } else {
            // Read real sensor data
            // Read AC Power Data
            acVoltage = pzem.voltage();
            acCurrent = pzem.current();
            acPower = pzem.power();
            acEnergy = pzem.energy();
            acFrequency = pzem.frequency();
            acPowerFactor = pzem.pf();
            
            // Check if AC is available
            if (!isnan(acVoltage) && acVoltage > 100) {
                acAvailable = true;
            } else {
                acAvailable = false;
                acVoltage = 0.0;
                acCurrent = 0.0;
                acPower = 0.0;
                acFrequency = 0.0;
                acPowerFactor = 0.0;
            }
        }
        
        // Update AC curve history
        acVoltageHistory[acCurveIndex] = acVoltage;
        acCurrentHistory[acCurveIndex] = acCurrent;
        acPowerHistory[acCurveIndex] = acPower;
        acPowerFactorHistory[acCurveIndex] = acPowerFactor;
        acCurveIndex = (acCurveIndex + 1) % CURVE_DATA_POINTS;
        
        // Update AC analytics
        if (acPower > acPeakPower) {
            acPeakPower = acPower;
        }
        acTotalEnergy = acEnergy;
        
        // Calculate AC average power
        float sumAC = 0.0;
        for (int i = 0; i < CURVE_DATA_POINTS; i++) {
            sumAC += acPowerHistory[i];
        }
        acAvgPower = sumAC / CURVE_DATA_POINTS;
        
        // Read Battery Data
        float busVoltage, current_A;
        
        if (simulationMode) {
            // Use simulated battery data
            busVoltage = simBatteryVoltage;
            current_A = simBatteryCurrent;
            
            // Override SOC with simulated value for more realistic demo
            batteryMonitor.update(busVoltage, current_A);
            // Note: The monitor will calculate its own SOC, but simulation keeps it realistic
            
        } else {
            // Read real sensor data
            busVoltage = ina219.getBusVoltage_V();
            float current_mA = ina219.getCurrent_mA();
            current_A = current_mA / 1000.0;
            batteryMonitor.update(busVoltage, current_A);
        }
        
        // Auto relay control based on AC availability (optional)
        // Uncomment if you want automatic switching
        // if (!acAvailable && !relayState) {
        //     digitalWrite(RELAY_PIN, HIGH);
        //     relayState = true;
        // }
        
        lastSampleTime = currentTime;
        
        // Debug output
        if (currentTime % 10000 < SAMPLE_INTERVAL) { // Every 10 seconds
            Serial.println("\n=== Status Update ===");
            if (simulationMode) {
                Serial.println("[SIMULATION MODE]");
                Serial.printf("Mode: %s\n", simACMode ? "AC Power" : "Inverter/Battery");
            }
            Serial.printf("AC: %.1fV, %.2fA, %.1fW, PF: %.2f\n", 
                         acVoltage, acCurrent, acPower, acPowerFactor);
            Serial.printf("Battery: %.2fV, %.2fA, SOC: %.1f%%, SOH: %.1f%%\n",
                         batteryMonitor.getVoltage(),
                         batteryMonitor.getCurrent(),
                         batteryMonitor.getSOC(),
                         batteryMonitor.getSOH());
            Serial.printf("Health: %s, R_int: %.1f mΩ\n",
                         batteryMonitor.getHealthStatus().c_str(),
                         batteryMonitor.getInternalResistance() * 1000);
            Serial.printf("Load Analytics - Peak: %.1fW, Avg: %.1fW, Factor: %.1f%%\n",
                         batteryMonitor.getPeakPower(),
                         batteryMonitor.getAvgPower(),
                         batteryMonitor.getLoadFactor());
        }
    }
}
