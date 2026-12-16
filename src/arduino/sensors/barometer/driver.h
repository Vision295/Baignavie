#ifndef BAROMETER_DRIVER_H
#define BAROMETER_DRIVER_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_LPS35HW.h>

// LPS33HW/LPS35HW configuration (matching src/real/sensorsParameters.h and testing/main2.ino)
#define BARO_I2C_ADDRESS  0x5D
#define BARO_I2C_CLOCK    100000
#define BARO_SAMPLE_DELAY 1000  // 1 Hz (BARO_SAMPLE_RATE = 1)

struct BarometerData {
    float temperatureC;
    float pressureHpa;
    bool valid;
};

class Barometer {
private:
    Adafruit_LPS35HW sensor;

public:
    bool initSensor(TwoWire &wire = Wire, uint8_t i2cAddr = BARO_I2C_ADDRESS);
    BarometerData readMeasurement();
};

#endif
