#ifndef DECIDE_H
#define DECIDE_H

#include "sensors.h" // !claude

// !claude : each field is 1 when its criterion is crossed, 0 otherwise
typedef struct decideThresholds {
    float accelerationThresohold;
    float gyroscopeThresohold;
    float spo2Thresohold;
    float fcThresohold;
    float temperatureThresohold;
    float pressureThresohold; // !claude
} decideThresholds;

decideThresholds computeThresholds(const SensorData &sensorData); // !claude : data passed in
float computeScoring(decideThresholds thresholds); // !claude

#endif
