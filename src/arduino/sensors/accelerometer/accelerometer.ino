#include "driver.h"

IMU imu;

void setup() {
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Initializing IMU (LSM6DS3)...");
    while (!imu.initSensor()) {
        Serial.println("IMU (LSM6DS3): Not found!");
        delay(2000);
    }

    Serial.println("IMU (LSM6DS3): OK. Calibrating... Keep board still for 2s.");
    imu.calibrateGyro();
    Serial.println("IMU (LSM6DS3): Calibration complete!");
    Serial.println("====================================");
}

void loop() {
    IMUData motion = imu.readAveragedMeasurement();

    Serial.print("Accel (g)  | X: "); Serial.print(motion.accelX, 3);
    Serial.print(" | Y: ");           Serial.print(motion.accelY, 3);
    Serial.print(" | Z: ");           Serial.println(motion.accelZ, 3);

    Serial.print("Gyro (dps) | X: "); Serial.print(motion.gyroX, 3);
    Serial.print(" | Y: ");           Serial.print(motion.gyroY, 3);
    Serial.print(" | Z: ");           Serial.println(motion.gyroZ, 3);
    Serial.println("------------------------------------");
}
