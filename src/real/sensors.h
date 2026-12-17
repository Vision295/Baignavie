#ifndef SENSORS_H
#define SENSORS_H

// Every field is NAN when its sensor is missing or its value is not valid. // !claude
typedef struct SensorData {
    float spo2;
    float heartRate;
    float temperature;
    float pressure;
    float acceleration[3];
    float gyroscope[3];
    float accelerationRms; // !claude : movement = std dev of |a| over the last reading (g)
    float gyroscopeRms;    // !claude : RMS of |gyro| over the last reading (dps)
} SensorData;

void initSensors();
SensorData readSensors();

float getSpO2();
float getHeartRate();
float getTemperature();

float getPressure();

void getAcceleration(float out[3]); // !claude : fills X, Y, Z
void getGyroscope(float out[3]);    // !claude : fills X, Y, Z

#endif
