#include <Arduino.h>

// ============================================================================
// HARDWARE PIN DEFINITIONS (ATmega328P Standalone / Arduino Uno Compatible)
// ============================================================================
const uint8_t PIN_PH_SENSOR     = A0;  // Analog pH Sensor Signal
const uint8_t PIN_EC_SENSOR     = A1;  // Analog EC/TDS Sensor Signal
const uint8_t PIN_FLOAT_SWITCH  = 2;   // Digital Water Level Float Switch (PD2)
const uint8_t PIN_PUMP_MAIN     = 3;   // Main Reservoir Circulation Pump (PD3)
const uint8_t PIN_PUMP_NUTRIENT = 4;   // Automated Nutrient Dosing Pump (PD4)

// Relay Logic Configuration (Active-LOW relays switch ON when output is LOW)
const uint8_t RELAY_ON  = LOW;
const uint8_t RELAY_OFF = HIGH;

// ============================================================================
// CROP CONFIGURATION: TOMATO HYDROPONIC SETPOINTS
// ============================================================================
const float EC_SETPOINT = 2.2f;        // Target EC for Tomatoes (2.0 - 2.5 mS/cm)
const float PH_SETPOINT = 6.0f;        // Target pH for Tomatoes (5.8 - 6.2)

// PID Dosing Calibration
const float Kp = 2000.0f;              // Proportional Gain (Dosing duration per EC error unit)
const float Ki = 5.0f;                 // Integral Gain (Accumulated error correction)
const float Kd = 300.0f;               // Derivative Gain (Rate of change damping)

// System Timing Configuration
const uint32_t SENSOR_SAMPLE_MS = 5000;   // Read sensors every 5 seconds
const uint32_t DOSING_CYCLE_MS   = 60000;  // Run PID calculation every 60 seconds (mixing delay)
const uint32_t MAX_PUMP_RUN_MS   = 8000;   // Safety Limit: Max 8-second pump pulse per cycle

// ============================================================================
// SYSTEM STATE VARIABLES
// ============================================================================
float currentEC = 0.0f;
float currentpH = 0.0f;

float pidError = 0.0f;
float previousError = 0.0f;
float integralSum = 0.0f;

uint32_t lastSampleTime = 0;
uint32_t lastDosingTime = 0;

// Helper function to read analog sensors with noise filtering
float readFilteredAnalog(uint8_t pin) {
    const uint8_t SAMPLES = 15;
    int readings[SAMPLES];

    for (uint8_t i = 0; i < SAMPLES; i++) {
        readings[i] = analogRead(pin);
        delay(5);
    }

    // Sort array to discard high/low noise spikes
    for (uint8_t i = 0; i < SAMPLES - 1; i++) {
        for (uint8_t j = i + 1; j < SAMPLES; j++) {
            if (readings[i] > readings[j]) {
                int temp = readings[i];
                readings[i] = readings[j];
                readings[j] = temp;
            }
        }
    }

    // Average middle 7 samples
    long sum = 0;
    for (uint8_t i = 4; i < 11; i++) {
        sum += readings[i];
    }
    return (float)sum / 7.0f;
}

float readEC() {
    float raw = readFilteredAnalog(PIN_EC_SENSOR);
    float voltage = (raw / 1023.0f) * 5.0f;
    float ec = voltage * 0.88f; // Calibration multiplier for EC probe
    return (ec < 0.0f) ? 0.0f : ec;
}

float readpH() {
    float raw = readFilteredAnalog(PIN_PH_SENSOR);
    float voltage = (raw / 1023.0f) * 5.0f;
    return 7.0f + ((2.5f - voltage) / 0.18f); // Standard pH probe conversion
}

void checkSafetyInterlocks() {
    // Check float switch (HIGH = Water level critically low)
    if (digitalRead(PIN_FLOAT_SWITCH) == HIGH) {
        digitalWrite(PIN_PUMP_MAIN, RELAY_OFF);
        digitalWrite(PIN_PUMP_NUTRIENT, RELAY_OFF);

        Serial.println(F("[SAFETY WARNING] Reservoir water low! Pumps halted."));
        while (digitalRead(PIN_FLOAT_SWITCH) == HIGH) {
            delay(1000); // Halt until reservoir is refilled
        }
        digitalWrite(PIN_PUMP_MAIN, RELAY_ON);
    }
}

void executePIDDosing(float deltaTimeSec) {
    pidError = EC_SETPOINT - currentEC;

    // Skip dosing if EC is optimal or over setpoint
    if (pidError <= 0.0f) {
        integralSum = 0.0f;
        previousError = 0.0f;
        Serial.println(F("[PID] Tomato nutrient levels are optimal."));
        return;
    }

    float Pout = Kp * pidError;
    integralSum += (pidError * deltaTimeSec);
    
    // Anti-windup clamping
    if (integralSum > 400.0f) integralSum = 400.0f;
    if (integralSum < 0.0f) integralSum = 0.0f;
    
    float Iout = Ki * integralSum;
    float Dout = Kd * ((pidError - previousError) / deltaTimeSec);
    previousError = pidError;

    uint32_t runDuration = (uint32_t)(Pout + Iout + Dout);

    // Apply safety caps
    if (runDuration > MAX_PUMP_RUN_MS) {
        runDuration = MAX_PUMP_RUN_MS;
        Serial.println(F("[SAFETY] Dosing pulse capped to max safe duration."));
    }

    if (runDuration > 250) {
        Serial.print(F("[DOSING] Adding nutrients for "));
        Serial.print(runDuration);
        Serial.println(F(" ms"));

        digitalWrite(PIN_PUMP_NUTRIENT, RELAY_ON);
        delay(runDuration);
        digitalWrite(PIN_PUMP_NUTRIENT, RELAY_OFF);
    }
}

void setup() {
    Serial.begin(115200);

    pinMode(PIN_FLOAT_SWITCH, INPUT_PULLUP);
    pinMode(PIN_PUMP_MAIN, OUTPUT);
    pinMode(PIN_PUMP_NUTRIENT, OUTPUT);

    // Safe initial states
    digitalWrite(PIN_PUMP_MAIN, RELAY_OFF);
    digitalWrite(PIN_PUMP_NUTRIENT, RELAY_OFF);

    // Start main water circulation
    digitalWrite(PIN_PUMP_MAIN, RELAY_ON);

    Serial.println(F("============================================="));
    Serial.println(F("   AUTOMATED TOMATO HYDROPONIC CONTROLLER   "));
    Serial.println(F("   Target EC: 2.2 mS/cm | Target pH: 6.0     "));
    Serial.println(F("============================================="));
}

void loop() {
    uint32_t now = millis();

    // 1. Check dry-run water level switch continuously
    checkSafetyInterlocks();

    // 2. Read sensors every 5 seconds
    if (now - lastSampleTime >= SENSOR_SAMPLE_MS) {
        lastSampleTime = now;
        currentEC = readEC();
        currentpH = readpH();

        Serial.print(F("pH: "));
        Serial.print(currentpH, 2);
        Serial.print(F(" | EC: "));
        Serial.print(currentEC, 2);
        Serial.println(F(" mS/cm"));
    }

    // 3. Process PID nutrient dosing loop every 60 seconds
    if (now - lastDosingTime >= DOSING_CYCLE_MS) {
        float deltaTime = (float)(now - lastDosingTime) / 1000.0f;
        lastDosingTime = now;
        executePIDDosing(deltaTime);
    }
}
