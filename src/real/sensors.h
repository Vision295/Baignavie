#ifndef SENSORS_H
#define SENSORS_H

typedef struct SensorData {
    float spo2;
    float heartRate;
    float temperature;
    float pressure;
    float acceleration[3];
    float gyroscope[3];
} SensorData;

void initSensors();
SensorData readSensors();

float getSpO2();
float getHeartRate();
float getTemperature();

float getPressure();

float getAcceleration();
float getGyroscope();

#endif