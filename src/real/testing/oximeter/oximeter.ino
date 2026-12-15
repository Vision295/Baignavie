#include "driver.h"

Oximeter oximeter;

void setup() {
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Initializing Oximeter (MAX30102)...");
    while (!oximeter.initSensor()) {
        Serial.println("Oximeter (MAX30102): Not found! Check wiring & 3V3 power.");
        delay(2000);
    }

    Serial.println("Oximeter (MAX30102): OK. Filling initial buffer (4s)...");
    oximeter.initBuffer();
    Serial.println("Ready. Place your finger on the sensor.");
    Serial.println("====================================");
}

void loop() {
    OximeterData oxygen = oximeter.readMeasurement();

    if (!oxygen.fingerDetected) {
        Serial.print("Oximeter   | No finger detected (IR=");
        Serial.print(oxygen.ir);
        Serial.println(")");
    } else {
        Serial.print("Oximeter   | HR: ");
        if (oxygen.validHeartRate) {
            Serial.print(oxygen.heartRate);
            Serial.print(" BPM");
        } else {
            Serial.print("Calc...");
        }

        Serial.print(" | SpO2: ");
        if (oxygen.validSPO2) {
            Serial.print(oxygen.spo2);
            Serial.print(" %");
        } else {
            Serial.print("Calc...");
        }

        Serial.print(" | IR=");
        Serial.print(oxygen.ir);
        Serial.print(" Red=");
        Serial.println(oxygen.red);
    }
}
