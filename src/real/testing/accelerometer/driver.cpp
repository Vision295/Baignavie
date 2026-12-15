#include "driver.h"

IMU::IMU()
    : sensor(I2C_MODE, IMU_I2C_ADDRESS),
      gyroOffsetX(0.0f),
      gyroOffsetY(0.0f),
      gyroOffsetZ(0.0f) {}

bool IMU::initSensor() {
    sensor.settings.accelRange = ACCEL_RANGE;
    sensor.settings.gyroRange = GYRO_RANGE;
    return sensor.begin() == 0;
}

void IMU::calibrateGyro() {
    delay(1000);

    float sumX = 0.0f;
    float sumY = 0.0f;
    float sumZ = 0.0f;

    for (int i = 0; i < GYRO_CALIB_SAMPLES; i++) {
        sumX += sensor.readFloatGyroX();
        sumY += sensor.readFloatGyroY();
        sumZ += sensor.readFloatGyroZ();
        delay(GYRO_CALIB_DELAY_MS);
    }

    gyroOffsetX = sumX / GYRO_CALIB_SAMPLES;
    gyroOffsetY = sumY / GYRO_CALIB_SAMPLES;
    gyroOffsetZ = sumZ / GYRO_CALIB_SAMPLES;
}

IMUData IMU::readMeasurement() {
    IMUData data;
    data.accelX = sensor.readFloatAccelX();
    data.accelY = sensor.readFloatAccelY();
    data.accelZ = sensor.readFloatAccelZ();

    data.gyroX = sensor.readFloatGyroX() - gyroOffsetX;
    data.gyroY = sensor.readFloatGyroY() - gyroOffsetY;
    data.gyroZ = sensor.readFloatGyroZ() - gyroOffsetZ;
    return data;
}

IMUData IMU::readAveragedMeasurement(int samples, unsigned long sampleDelayMs) {
    IMUData avg = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    if (samples <= 0) {
        return readMeasurement();
    }

    for (int i = 0; i < samples; i++) {
        IMUData sample = readMeasurement();
        avg.accelX += sample.accelX;
        avg.accelY += sample.accelY;
        avg.accelZ += sample.accelZ;
        avg.gyroX += sample.gyroX;
        avg.gyroY += sample.gyroY;
        avg.gyroZ += sample.gyroZ;
        delay(sampleDelayMs);
    }

    avg.accelX /= samples;
    avg.accelY /= samples;
    avg.accelZ /= samples;
    avg.gyroX /= samples;
    avg.gyroY /= samples;
    avg.gyroZ /= samples;
    return avg;
}
