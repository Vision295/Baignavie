#include "IMU.h"
#include "Oximeter.h"

IMU imu;
Oximeter oximeter;

void setup() {
    Serial.begin(115200);

    if (!imu.initSensor()) while (true);
    if (!oximeter.initSensor()) while (true);

    oximeter.initBuffer();
}

void loop() {
    IMUData motion = imu.readMeasurement();
    OximeterData oxygen = oximeter.readMeasurement();

    Serial.print("{\"heart_rate\":");
    Serial.print(oxygen.heartRate);
    Serial.print(",\"spo2\":");
    Serial.print(oxygen.spo2);

    Serial.print(",\"accel_x\":");
    Serial.print(motion.accelX);
    Serial.print(",\"accel_y\":");
    Serial.print(motion.accelY);
    Serial.print(",\"accel_z\":");
    Serial.print(motion.accelZ);

    Serial.print(",\"gyro_x\":");
    Serial.print(motion.gyroX);
    Serial.print(",\"gyro_y\":");
    Serial.print(motion.gyroY);
    Serial.print(",\"gyro_z\":");
    Serial.print(motion.gyroZ);

    Serial.println("}");
}