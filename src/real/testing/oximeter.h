#ifndef OXIMETER_H
#define OXIMETER_H

#include <Arduino.h>
#include <Wire.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"

struct OximeterData {
    int32_t heartRate;
    int32_t spo2;
    bool validHeartRate;
    bool validSPO2;
};

class Oximeter {
private:
    static const int BUFFER_SIZE = 100;
    static const int NEW_SAMPLES = 25;

    MAX30105 sensor;

    uint32_t irBuffer[BUFFER_SIZE];
    uint32_t redBuffer[BUFFER_SIZE];

    OximeterData data;

    void readSample(uint32_t &red, uint32_t &ir);
    void calculate();

public:
    bool initSensor(TwoWire &wire = Wire);
    void initBuffer();
    OximeterData readMeasurement();
};

#endif