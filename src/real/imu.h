#pragma once

#include <LSM6DS3.h>

struct IMUData {
    float accelX, accelY, accelZ;
    float gyroX, gyroY, gyroZ;
};

class IMU {
public:
    bool initSensor();
    IMUData readMeasurement();

private:
    LSM6DS3 sensor = LSM6DS3(I2C_MODE, 0x6A);
};