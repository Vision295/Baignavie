#include <math.h>
#include "decide.h"
#include "decideThreshold.h"

/*
 * Minimal decision: every criterion gives 0 or 1, the score is their sum,
 * the alert is raised when score >= DECIDE_ALERT_SCORE (see real/main.cpp).
 * NAN values (missing sensor, no finger) never cross a criterion.
 */

// !claude : references taken from the first valid reading (to be replaced by a calibration phase)
static float spo2Ref = NAN, heartRateRef = NAN, pressureRef = NAN;
// !claude : consecutive readings (~1 s each) where a criterion holds
static int accelCount = 0, gyroCount = 0, spo2Count = 0, hrCount = 0;

// !claude : 1 once cond has held for DECIDE_WINDOW_READINGS consecutive readings
static float sustained(bool cond, int &count) {
    count = cond ? count + 1 : 0;
    return count >= DECIDE_WINDOW_READINGS ? 1.0f : 0.0f;
}

float computeAccelerationThreshold(float accelerationRms) {
    // A_RMS <= 20% * A_ref
    return sustained(accelerationRms <= ARMS_RATE / 100.0f * ACCEL_RMS_REF, accelCount); // !claude
}

float computeGyroscopeThreshold(float gyroscopeRms) {
    // G_RMS <= 20% * G_ref
    return sustained(gyroscopeRms <= GRMS_RATE / 100.0f * GYRO_RMS_REF, gyroCount); // !claude
}

float computeSpO2Threshold(float spo2) {
    // delta SpO2 = SpO2 -SpO2_ref; SpO2 < 94% ET baisse >= 4points pendant au moins 10 s
    if (isnan(spo2Ref)) spo2Ref = spo2; // !claude
    return sustained(spo2 < SPO2_MIN && spo2Ref - spo2 >= SPO2_DROP_MAX, spo2Count); // !claude
}

float computeHeartRateThreshold(float heartRate) {
    /*(FC mesurée - FC_ref) >= 30 bpm sur 10s*/
    if (isnan(heartRateRef)) heartRateRef = heartRate; // !claude
    return sustained(heartRate - heartRateRef >= HR_DELTA_MAX, hrCount); // !claude
}

float computePressureThreshold(float pressure) {
    // delta P = P - P0, Moyenne glissante sur 1s; delta P > 2 hPa ?
    if (isnan(pressureRef)) pressureRef = pressure; // !claude
    return (pressure - pressureRef > PRESSURE_DELTA_MAX) ? 1.0f : 0.0f; // !claude
}

float computeTemperatureThreshold(float temperature) {
    // Calcul d’une fonction de la température. Plus l’eau va être froide, plus il faut baisser le seuil car plus dangereux
    return (temperature < TEMP_COLD) ? 1.0f : 0.0f; // !claude
}

decideThresholds computeThresholds(const SensorData &sensorData) {
    // Implement logic to compute thresholds based on the sensor values
    decideThresholds thresholds;
    // Set the threshold values based on the sensor data
    thresholds.accelerationThresohold = computeAccelerationThreshold(sensorData.accelerationRms);
    thresholds.gyroscopeThresohold = computeGyroscopeThreshold(sensorData.gyroscopeRms);
    thresholds.spo2Thresohold = computeSpO2Threshold(sensorData.spo2);
    thresholds.fcThresohold = computeHeartRateThreshold(sensorData.heartRate);
    thresholds.temperatureThresohold = computeTemperatureThreshold(sensorData.temperature);
    thresholds.pressureThresohold = computePressureThreshold(sensorData.pressure); // !claude

    return thresholds;
}

float computeScoring(decideThresholds thresholds) {
    // !claude : one point per crossed criterion
    return thresholds.accelerationThresohold + thresholds.gyroscopeThresohold
         + thresholds.spo2Thresohold + thresholds.fcThresohold
         + thresholds.temperatureThresohold + thresholds.pressureThresohold;
}
