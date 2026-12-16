#ifndef OXIMETER_DRIVER_H
#define OXIMETER_DRIVER_H

#include <Arduino.h>
#include <Wire.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"

// MAX30102 configuration (matching src/real/sensorsParameters.h and testing/main2.ino)
#define OXI_LED_BRIGHTNESS    60
#define OXI_SAMPLE_AVERAGING  4
#define OXI_LED_MODE          2       // Red + IR
#define OXI_SAMPLE_RATE       100     // 100 Hz / 4 avg = 25 effective samples/sec
#define OXI_PULSE_WIDTH       411
#define OXI_ADC_RANGE         4096
#define OXI_BUFFER_LENGTH     100     // 4 seconds window at 25 sps
#define OXI_NEW_SAMPLES       25      // Update every ~1 second
#define OXI_FINGER_THRESHOLD  50000UL

struct OximeterData {
    int32_t heartRate;
    int32_t spo2;
    bool validHeartRate;
    bool validSPO2;
    bool fingerDetected;
    uint32_t ir;
    uint32_t red;
};

class Oximeter {
private:
    MAX30105 sensor;

    uint32_t irBuffer[OXI_BUFFER_LENGTH];
    uint32_t redBuffer[OXI_BUFFER_LENGTH];

    OximeterData data;

    void readSample(uint32_t &red, uint32_t &ir);
    void calculate();

public:
    bool initSensor(TwoWire &wire = Wire);
    void initBuffer();
    OximeterData readMeasurement();
};

#endif
