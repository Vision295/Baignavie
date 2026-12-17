#include "decide.h"
#include "sensors.h"
#include "sensorsParameters.h"

/*
c: here is the decide architecture code. I want you to put replace all the raw values by thresholds 
used in the sensorsParameters.h file. 
c: your goal on this file is to make a very minimal decision process. We will write some more complex algorithms later on
you should use the structure I am giving you and just write the values in some variables in the sensorsParameters.h
*/

SensorData sensorData;

decideThresholds computeThresholds() {
    // some form of data = readSensors();
    sensorData = readSensors();
    // Implement logic to compute thresholds based on the sensor values
    decideThresholds thresholds;
    // Set the threshold values based on the sensor data
    thresholds.accelerationThresohold = computeAccelerationThreshold(sensorData.acceleration);
    thresholds.gyroscopeThresohold = computeGyroscopeThreshold(sensorData.gyroscope);
    thresholds.spo2Thresohold = computeSpO2Threshold(sensorData.spo2);
    thresholds.fcThresohold = computeHeartRateThreshold(sensorData.heartRate);
    thresholds.temperatureThresohold = computeTemperatureThreshold(sensorData.temperature);

    return thresholds;
}

float computeAccelerationThreshold(float acceleration[3]) {
    // A_RMS <= 20% * A_ref
    return acceleration[0] * 0.1f < 0.2f; 
}

float computeGyroscopeThreshold(float gyroscope[3]) {
    // G_RMS <= 20% * G_ref
    return gyroscope[0] * 0.1f; 
}

float computeSpO2Threshold(float spo2) {
    // delta SpO2 = SpO2 -SpO2_ref; SpO2 < 94% ET baisse >= 4points pendant au moins 10 s 
    return spo2 * 0.1f - 0.2f; 
}

float computeHeartRateThreshold(float heartRate) {
    /*(FC mesurée - FC_ref) >= 30 bpm sur 10s*/
    return heartRate * 0.1f - 0.2f; 
}

float computePressureThreshold(float pressure) {
    // delta P = P - P0, Moyenne glissante sur 1s; delta P > 2 hPa ?
    return pressure * 0.1f - 0.2f;
}

float computeTemperatureThreshold(float temperature) {
    // Calcul d’une fonction de la température. Plus l’eau va être froide, plus il faut baisser le seuil car plus dangereux
    return temperature * 0.1f - 0.2f; 
}

float computeScoring(decideThresholds thresholds) {
    // Implement logic to compute scoring based on the thresholds
    float score = 0.0f;
    // Example scoring logic (you can modify this based on your requirements)
    if (thresholds.accelerationThresohold > 0.2f) {
        score += 1.0f;
    }
    if (thresholds.gyroscopeThresohold > 0.2f) {
        score += 1.0f;
    }
    if (thresholds.spo2Thresohold < 94.0f) {
        score += 1.0f;
    }
    if (thresholds.fcThresohold >= 30.0f) {
        score += 1.0f;
    }
    if (thresholds.temperatureThresohold < 20.0f) {
        score += 1.0f;
    }

    return score;
}