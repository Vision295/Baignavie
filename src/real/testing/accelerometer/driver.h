#ifndef DRIVER_H
#define DRIVER_H

#include <Arduino.h>
#include <LSM6DS3.h>

// LSM6DS3 onboard IMU configuration (matching src/real/sensorsParameters.h and testing/main2.ino)
#define IMU_I2C_ADDRESS       0x6A
#define ACCEL_RANGE           2       // +/- 2g
#define GYRO_RANGE            245     // +/- 245 dps
#define GYRO_CALIB_SAMPLES    200
#define GYRO_CALIB_DELAY_MS   5
#define IMU_AVERAGE_SAMPLES   25
#define IMU_SAMPLE_DELAY_MS   40      // 25 x 40ms = 1 second

struct IMUData {
    float accelX, accelY, accelZ;
    float gyroX, gyroY, gyroZ;
};

class IMU {
private:
    LSM6DS3 sensor;
    float gyroOffsetX;
    float gyroOffsetY;
    float gyroOffsetZ;

public:
    IMU();
    bool initSensor();
    void calibrateGyro();
    IMUData readMeasurement();
    IMUData readAveragedMeasurement(int samples = IMU_AVERAGE_SAMPLES, unsigned long sampleDelayMs = IMU_SAMPLE_DELAY_MS);
};

#endif
