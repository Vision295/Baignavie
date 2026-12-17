#include "IMU.h"

bool IMU::initSensor() {
    return sensor.begin() == 0;
}

IMUData IMU::readMeasurement() {
    IMUData data;

    data.accelX = sensor.readFloatAccelX();
    data.accelY = sensor.readFloatAccelY();
    data.accelZ = sensor.readFloatAccelZ();

    data.gyroX = sensor.readFloatGyroX();
    data.gyroY = sensor.readFloatGyroY();
    data.gyroZ = sensor.readFloatGyroZ();

    return data;
}