#include <Arduino.h>
#include <math.h>
#include "sensors.h"
#include "sensorsParameters.h"
#include "decide.h"
#include "decideThreshold.h"
#include "actioners.h"

// !claude : prints one JSON field, NAN becomes null so the line stays valid JSON
static void printField(const char *key, float value, bool first = false) {
    Serial.print(first ? "{\"" : ",\"");
    Serial.print(key);
    Serial.print("\":");
    if (isnan(value)) Serial.print("null");
    else Serial.print(value);
}

void setup() {
    Serial.begin(SERIAL_BAUD_RATE);
    initActioners(); // !claude
    initSensors();   // !claude
}

void loop() {
    SensorData data = readSensors();                       // !claude : ~1 s
    float score = computeScoring(computeThresholds(data)); // !claude
    if (score >= DECIDE_ALERT_SCORE) activateBuzzer();     // !claude
    else deactivateBuzzer();                               // !claude

    // !claude : same JSON keys as testing/main.ino + pressure, temperature, score
    printField("heart_rate", data.heartRate, true);
    printField("spo2", data.spo2);
    printField("pressure", data.pressure);
    printField("temperature", data.temperature);
    printField("accel_x", data.acceleration[0]);
    printField("accel_y", data.acceleration[1]);
    printField("accel_z", data.acceleration[2]);
    printField("gyro_x", data.gyroscope[0]);
    printField("gyro_y", data.gyroscope[1]);
    printField("gyro_z", data.gyroscope[2]);
    printField("score", score);
    Serial.println("}");
}
